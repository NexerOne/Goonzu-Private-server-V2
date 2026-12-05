"""Pre-release Content Visibility (Items/Mobs/Hunting Grounds) & Map Editor backend."""

from __future__ import annotations

from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import threading
import time
from typing import Any

from .config import REPO_ROOT, RUNTIME_DIR, TOOLS_DIR
from .game_data import EXCLUDED_ITEM_FILES, decode_luminary_text, encode_luminary_ncr_text
from .patch_server import PATCH_DIR

MAP_HEADER_STRUCT = struct.Struct("<II128sIhhiiBxh")  # 156 bytes matching cltMapHeader
DEFAULT_CLIENT_DIR = REPO_ROOT.parent / "Luminary_Client"
DEFAULT_VISIBILITY_STATE_PATH = TOOLS_DIR / "visibility_state.json"


def _load_text_mgr_map(candidates: list[Path]) -> dict[int, str]:
    """Load ID -> string lookup from TextMgr NCR/TSV files."""
    out: dict[int, str] = {}
    for p in candidates:
        if not p.is_file():
            continue
        try:
            txt = decode_luminary_text(p.read_bytes())
        except Exception:
            continue
        for line in txt.splitlines():
            parts = line.split("\t", 1)
            if len(parts) == 2 and parts[0].strip().isdigit():
                val = parts[1].strip()
                if val:
                    out[int(parts[0].strip())] = val
        if out:
            return out
    return out


_KOREAN_MAP_TRANSLATIONS: dict[str, str] = {
    "중국클론맵1": "China Clone Map 1",
    "중국클론맵2": "China Clone Map 2",
    "중국클론맵3": "China Clone Map 3",
    "중국클론맵4": "China Clone Map 4",
    "중국클론맵5": "China Clone Map 5",
    "중국클론맵6": "China Clone Map 6",
    "고려섬해변": "KoreaIsland Beach",
    "고려섬정글": "KoreaIsland Jungle",
    "고려섬돌산": "KoreaIsland StoneMountain",
}


def _has_non_ascii(s: str) -> bool:
    return any(ord(ch) > 127 for ch in s)


def _load_village_names(server_dir: Path, client_dir: Path) -> dict[int, str]:
    """Load VillageUnique -> TownName mapping from Data/villageinfoE.txt."""
    for base in (server_dir, client_dir):
        p = base / "Data" / "villageinfoE.txt"
        if not p.is_file():
            continue
        try:
            tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
        except Exception:
            continue
        u_col = tbl.col_idx("unique")
        n_col = tbl.col_idx("townname", "name")
        if u_col < 0 or n_col < 0:
            continue
        out: dict[int, str] = {}
        for r in tbl.rows:
            if len(r) > max(u_col, n_col) and r[u_col].strip().isdigit():
                tname = r[n_col].strip()
                if tname:
                    out[int(r[u_col].strip())] = tname
        if out:
            return out
    return {}


def _resolve_map_display_name(
    map_index: int,
    raw_name: str,
    village_unique: int,
    folder: str,
    hunt_text: str,
    village_names: dict[int, str],
) -> str:
    """Resolve friendly English display name for NoName or Korean/UTF-8 map rows."""
    cleaned = _KOREAN_MAP_TRANSLATIONS.get(raw_name.strip(), raw_name.strip())
    cleaned = cleaned.replace("\u2019", "'").replace("\u2018", "'")
    if cleaned and cleaned.lower() != "noname" and not _has_non_ascii(cleaned):
        return cleaned
    if hunt_text and not _has_non_ascii(hunt_text):
        return hunt_text
    if village_unique > 0 and village_unique in village_names:
        vname = village_names[village_unique]
        if map_index == village_unique:
            return f"{vname} (Village)"
        return f"{vname} ({folder or 'Submap'})"
    fl = (folder or "").lower()
    if fl.startswith("hunt"):
        return f"Village Hunt {folder[4:]} (#{map_index})"
    if fl == "beginner1":
        return f"Reserved Slot ({folder} #{map_index})"
    if folder:
        return f"{folder} (#{map_index})"
    return f"Map #{map_index}"


@dataclass
class NDataTable:
    """In-memory representation of an NDataLoader (<data> ... <End>) tab-separated file."""

    headers: list[str]
    rows: list[list[str]]
    preamble: list[str]
    epilogue: list[str]

    @property
    def lower_headers(self) -> list[str]:
        return [h.strip().lower() for h in self.headers]

    def col_idx(self, *names: str) -> int:
        lh = self.lower_headers
        for name in names:
            nl = name.lower()
            if nl in lh:
                return lh.index(nl)
        return -1

    def to_text(self) -> str:
        body: list[str] = []
        body.extend(self.preamble)
        for row in self.rows:
            if len(row) < len(self.headers):
                padded = row + [""] * (len(self.headers) - len(row))
            else:
                padded = row
            body.append("\t".join(padded))
        body.extend(self.epilogue)
        return "\r\n".join(body) + "\r\n"

    @classmethod
    def parse(cls, text: str) -> "NDataTable":
        lines = text.replace("\r\n", "\n").replace("\r", "\n").split("\n")
        if lines and lines[-1] == "":
            lines.pop()
        data_idx = next((i for i, l in enumerate(lines) if l.strip().lower() == "<data>"), -1)
        if data_idx < 0 or data_idx + 1 >= len(lines):
            raise ValueError("Missing <data> header section")
        headers = lines[data_idx + 1].split("\t")
        end_idx = len(lines)
        for i in range(data_idx + 2, len(lines)):
            if lines[i].strip().lower().startswith("<end>"):
                end_idx = i
                break
        preamble = lines[: data_idx + 2]
        epilogue = lines[end_idx:]
        rows: list[list[str]] = []
        for raw in lines[data_idx + 2 : end_idx]:
            if not raw.strip():
                continue
            rows.append(raw.split("\t"))
        return cls(headers=headers, rows=rows, preamble=preamble, epilogue=epilogue)


def _split_flags(raw: str) -> list[str]:
    parts = [p.strip() for p in raw.split("|") if p.strip() and p.strip() != "0"]
    seen: list[str] = []
    for p in parts:
        if p not in seen:
            seen.append(p)
    return seen


def _join_flags(flags: list[str]) -> str:
    return "|".join(flags) if flags else "0"


def _sync_write_ncr(
    rel_path: str,
    text: str,
    server_dir: Path,
    client_dir: Path,
    patch_dir: Path,
) -> list[str]:
    """Write encrypted NCR text atomically to server, client, and patch staging."""
    encoded = encode_luminary_ncr_text(text)
    rel = Path(rel_path)
    targets = [server_dir / rel, client_dir / rel, patch_dir / rel]
    written_real: set[Path] = set()
    written_paths: list[str] = []

    for idx, dst in enumerate(targets):
        # Always sync patch_dir; sync client_dir only if it exists (or primary didn't cover it via junction)
        if idx == 1 and not client_dir.exists():
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        resolved = Path(os.path.realpath(dst))
        if resolved in written_real:
            continue
        # Keep a one-time backup of the previous file so the FIRST overwrite is
        # reversible, but only where the file is actually live (server and
        # client). patch_files/ is staging: backing up there means every editor
        # save leaves a .orig.bak that the patcher would then ship to players.
        if dst.is_file() and idx != 2:
            bak = dst.with_name(dst.name + ".orig.bak")
            if not bak.exists():
                shutil.copy2(dst, bak)
        tmp = dst.with_name(dst.name + ".tmp")
        tmp.write_bytes(encoded)
        tmp.replace(dst)
        written_real.add(resolved)
        written_paths.append(str(dst))

    return written_paths


def _resolve_readable(rel_path: str, server_dir: Path, client_dir: Path) -> Path | None:
    for base in (server_dir, client_dir):
        p = base / rel_path
        if p.is_file():
            return p
    return None


class ContentVisibilityManager:
    """Manage pre-release visibility of Items, Mobs, and Hunting Grounds/Dungeons."""

    def __init__(
        self,
        server_dir: Path | None = None,
        client_dir: Path | None = None,
        patch_dir: Path | None = None,
        state_path: Path | None = None,
    ) -> None:
        self._lock = threading.Lock()
        self.server_dir = server_dir or (RUNTIME_DIR / "GameServer")
        self.client_dir = client_dir or DEFAULT_CLIENT_DIR
        self.patch_dir = patch_dir or PATCH_DIR
        self.state_path = state_path or DEFAULT_VISIBILITY_STATE_PATH

    def _load_state(self) -> dict[str, Any]:
        if self.state_path.is_file():
            try:
                data = json.loads(self.state_path.read_text(encoding="utf-8"))
                if isinstance(data, dict):
                    return {
                        "items": data.get("items") if isinstance(data.get("items"), dict) else {},
                        "mobs": data.get("mobs") if isinstance(data.get("mobs"), dict) else {},
                        "hunting_grounds": data.get("hunting_grounds")
                        if isinstance(data.get("hunting_grounds"), dict)
                        else {},
                    }
            except Exception:
                pass
        return {"items": {}, "mobs": {}, "hunting_grounds": {}}

    def _save_state(self, state: dict[str, Any]) -> None:
        self.state_path.parent.mkdir(parents=True, exist_ok=True)
        tmp = self.state_path.with_suffix(".tmp")
        tmp.write_text(json.dumps(state, indent=2, ensure_ascii=False), encoding="utf-8")
        tmp.replace(self.state_path)

    def _item_names(self) -> dict[int, str]:
        return _load_text_mgr_map(
            [
                self.server_dir / "TextMgr" / "TextMgr_Item_ENG.ntx",
                self.client_dir / "TextMgr" / "TextMgr_Item_ENG.ntx",
            ]
        )

    def _text_names(self) -> dict[int, str]:
        return _load_text_mgr_map(
            [
                self.server_dir / "TextMgr" / "TextMgr_Text_ENG.ntx",
                self.client_dir / "TextMgr" / "TextMgr_Text_ENG.ntx",
            ]
        )

    def _item_data_dir(self) -> Path | None:
        for base in (self.server_dir, self.client_dir):
            d = base / "Item" / "Data"
            if d.is_dir() and any(d.glob("ItemType*E.txt")):
                return d
        return None

    # ------------------------------------------------------------------
    # Summary
    # ------------------------------------------------------------------
    def get_summary(self) -> dict[str, Any]:
        with self._lock:
            st = self._load_state()
        return {
            "ok": True,
            "stashed": {
                "items": len(st["items"]),
                "mobs": len(st["mobs"]),
                "hunting_grounds": len(st["hunting_grounds"]),
            },
        }

    # ------------------------------------------------------------------
    # Items (Item/Data/ItemType*E.txt)
    # ------------------------------------------------------------------
    def list_items(
        self,
        query: str = "",
        category: str = "",
        hidden_only: bool = False,
        limit: int = 150,
    ) -> dict[str, Any]:
        item_dir = self._item_data_dir()
        if item_dir is None:
            return {"ok": False, "error": "Item/Data directory not found", "items": []}

        names = self._item_names()
        q = query.strip().lower()
        cat_filter = category.strip().lower()
        results: list[dict[str, Any]] = []
        categories: list[str] = []
        total_items = 0
        hidden_count = 0

        for path in sorted(item_dir.glob("ItemType*E.txt")):
            if path.name in EXCLUDED_ITEM_FILES:
                continue
            cat = path.stem[len("ItemType") :]
            if cat.endswith("E"):
                cat = cat[:-1]
            if cat not in categories:
                categories.append(cat)
            if cat_filter and cat.lower() != cat_filter:
                continue
            try:
                tbl = NDataTable.parse(decode_luminary_text(path.read_bytes()))
            except Exception:
                continue

            uid_col = tbl.col_idx("unique")
            if uid_col < 0:
                uid_col = 0
            name_col = tbl.col_idx("namee", "name")
            if name_col < 0:
                name_col = 1
            show_col = tbl.col_idx("showlist")
            atb_col = tbl.col_idx("atb")

            for row in tbl.rows:
                if len(row) <= uid_col:
                    continue
                raw_uid = row[uid_col].strip()
                if not raw_uid.isdigit():
                    continue
                uid = int(raw_uid)
                if uid <= 0:
                    continue
                raw_name = row[name_col].strip() if len(row) > name_col else ""
                name = names.get(uid) or raw_name or f"Item #{uid}"
                show_list = 1
                if show_col >= 0 and len(row) > show_col and row[show_col].strip().isdigit():
                    show_list = int(row[show_col].strip())
                atb = row[atb_col].strip() if (atb_col >= 0 and len(row) > atb_col) else ""
                is_hidden = (show_col >= 0 and show_list == 0) or ("ITEMATB_HIDECOMBOLIST" in atb)

                total_items += 1
                if is_hidden:
                    hidden_count += 1
                if hidden_only and not is_hidden:
                    continue
                if q and q not in str(uid) and q not in name.lower() and q not in cat.lower():
                    continue
                results.append(
                    {
                        "unique": uid,
                        "name": name,
                        "category": cat,
                        "file": f"Item/Data/{path.name}",
                        "show_list": show_list,
                        "atb": atb,
                        "hidden": is_hidden,
                    }
                )

        results.sort(key=lambda x: x["unique"])
        return {
            "ok": True,
            "total": total_items,
            "hidden_total": hidden_count,
            "categories": sorted(categories),
            "items": results[: max(1, min(limit, 500))],
        }

    def set_item_hidden(self, item_unique: int, hidden: bool) -> dict[str, Any]:
        if item_unique <= 0:
            return {"ok": False, "error": "Invalid item_unique"}
        item_dir = self._item_data_dir()
        if item_dir is None:
            return {"ok": False, "error": "Item/Data directory not found"}

        with self._lock:
            state = self._load_state()
            names = self._item_names()

            for path in sorted(item_dir.glob("ItemType*E.txt")):
                if path.name in EXCLUDED_ITEM_FILES:
                    continue
                try:
                    tbl = NDataTable.parse(decode_luminary_text(path.read_bytes()))
                except Exception:
                    continue
                uid_col = tbl.col_idx("unique")
                if uid_col < 0:
                    uid_col = 0
                show_col = tbl.col_idx("showlist")
                atb_col = tbl.col_idx("atb")
                name_col = tbl.col_idx("namee", "name")
                if name_col < 0:
                    name_col = 1

                for row in tbl.rows:
                    if len(row) <= uid_col or row[uid_col].strip() != str(item_unique):
                        continue
                    key = str(item_unique)
                    cur_show = row[show_col].strip() if (show_col >= 0 and len(row) > show_col) else "1"
                    cur_atb = row[atb_col].strip() if (atb_col >= 0 and len(row) > atb_col) else "0"
                    rel_path = f"Item/Data/{path.name}"

                    if hidden:
                        if key not in state["items"]:
                            state["items"][key] = {
                                "file": rel_path,
                                "show_list": cur_show,
                                "atb": cur_atb,
                            }
                        if show_col >= 0:
                            while len(row) <= show_col:
                                row.append("")
                            row[show_col] = "0"
                        if atb_col >= 0:
                            while len(row) <= atb_col:
                                row.append("")
                            flags = _split_flags(cur_atb)
                            for f in ("ITEMATB_HIDECOMBOLIST", "ITEMATB_NOTRADE"):
                                if f not in flags:
                                    flags.append(f)
                            row[atb_col] = _join_flags(flags)
                    else:
                        snap = state["items"].pop(key, None)
                        if show_col >= 0:
                            while len(row) <= show_col:
                                row.append("")
                            row[show_col] = str(snap.get("show_list", "1")) if snap else "1"
                        if atb_col >= 0:
                            while len(row) <= atb_col:
                                row.append("")
                            if snap and "atb" in snap:
                                row[atb_col] = str(snap["atb"])
                            else:
                                flags = [
                                    f
                                    for f in _split_flags(cur_atb)
                                    if f not in ("ITEMATB_HIDECOMBOLIST", "ITEMATB_NOTRADE")
                                ]
                                row[atb_col] = _join_flags(flags)

                    _sync_write_ncr(rel_path, tbl.to_text(), self.server_dir, self.client_dir, self.patch_dir)
                    self._save_state(state)
                    disp_name = names.get(item_unique) or (row[name_col].strip() if len(row) > name_col else f"Item #{item_unique}")
                    return {
                        "ok": True,
                        "unique": item_unique,
                        "name": disp_name,
                        "file": rel_path,
                        "hidden": hidden,
                        "restart_required": True,
                    }

        return {"ok": False, "error": f"Item #{item_unique} not found in ItemType*E.txt"}

    # ------------------------------------------------------------------
    # Mobs (Data/KindInfo_Create.txt)
    # ------------------------------------------------------------------
    def list_mobs(
        self,
        query: str = "",
        hidden_only: bool = False,
        limit: int = 150,
    ) -> dict[str, Any]:
        p = _resolve_readable("Data/KindInfo_Create.txt", self.server_dir, self.client_dir)
        if p is None:
            return {"ok": False, "error": "Data/KindInfo_Create.txt not found", "mobs": []}

        tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
        text_names = self._text_names()
        k_col = tbl.col_idx("kindtype")
        atb_col = tbl.col_idx("atb")
        svc_col = tbl.col_idx("serviceareaatb")
        name_col = tbl.col_idx("name")
        sort_col = tbl.col_idx("sortnum")

        q = query.strip().lower()
        mobs: list[dict[str, Any]] = []
        total = 0
        hidden_total = 0

        for row in tbl.rows:
            if len(row) <= max(k_col, atb_col, svc_col):
                continue
            kind = row[k_col].strip()
            atb = row[atb_col].strip()
            if not kind or "ATB_MONSTER" not in _split_flags(atb):
                continue
            svc = row[svc_col].strip()
            name_id = row[name_col].strip() if (name_col >= 0 and len(row) > name_col) else ""
            name = text_names.get(int(name_id), kind) if name_id.isdigit() else kind
            sort_num = int(row[sort_col].strip()) if (sort_col >= 0 and len(row) > sort_col and row[sort_col].strip().isdigit()) else 0

            svc_flags = _split_flags(svc)
            atb_flags = _split_flags(atb)
            is_hidden = ("SERVICEAREA_ATB_ENGLISH" not in svc_flags) or ("ATB_WARMONSTER" in atb_flags)

            total += 1
            if is_hidden:
                hidden_total += 1
            if hidden_only and not is_hidden:
                continue
            if q and q not in kind.lower() and q not in name.lower():
                continue

            mobs.append(
                {
                    "kind_type": kind,
                    "name": name,
                    "sort_num": sort_num,
                    "atb": atb,
                    "service_area_atb": svc,
                    "hidden": is_hidden,
                }
            )

        return {
            "ok": True,
            "total": total,
            "hidden_total": hidden_total,
            "mobs": mobs[: max(1, min(limit, 500))],
        }

    def set_mob_hidden(self, kind_type: str, hidden: bool) -> dict[str, Any]:
        kind = kind_type.strip()
        if not kind:
            return {"ok": False, "error": "kind_type is required"}
        p = _resolve_readable("Data/KindInfo_Create.txt", self.server_dir, self.client_dir)
        if p is None:
            return {"ok": False, "error": "Data/KindInfo_Create.txt not found"}

        with self._lock:
            state = self._load_state()
            tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
            k_col = tbl.col_idx("kindtype")
            atb_col = tbl.col_idx("atb")
            svc_col = tbl.col_idx("serviceareaatb")
            name_col = tbl.col_idx("name")
            text_names = self._text_names()

            for row in tbl.rows:
                if len(row) <= max(k_col, atb_col, svc_col):
                    continue
                if row[k_col].strip() != kind:
                    continue
                cur_atb = row[atb_col].strip()
                cur_svc = row[svc_col].strip()

                if hidden:
                    if kind not in state["mobs"]:
                        state["mobs"][kind] = {"atb": cur_atb, "service_area_atb": cur_svc}
                    atb_flags = _split_flags(cur_atb)
                    if "ATB_WARMONSTER" not in atb_flags:
                        atb_flags.append("ATB_WARMONSTER")
                    svc_flags = [f for f in _split_flags(cur_svc) if f != "SERVICEAREA_ATB_ENGLISH"]
                    row[atb_col] = _join_flags(atb_flags)
                    row[svc_col] = _join_flags(svc_flags)
                else:
                    snap = state["mobs"].pop(kind, None)
                    if snap:
                        row[atb_col] = str(snap.get("atb", cur_atb))
                        row[svc_col] = str(snap.get("service_area_atb", cur_svc))
                    else:
                        atb_flags = [f for f in _split_flags(cur_atb) if f != "ATB_WARMONSTER"]
                        svc_flags = _split_flags(cur_svc)
                        if "SERVICEAREA_ATB_ENGLISH" not in svc_flags:
                            svc_flags.append("SERVICEAREA_ATB_ENGLISH")
                        row[atb_col] = _join_flags(atb_flags)
                        row[svc_col] = _join_flags(svc_flags)

                _sync_write_ncr("Data/KindInfo_Create.txt", tbl.to_text(), self.server_dir, self.client_dir, self.patch_dir)
                self._save_state(state)
                name_id = row[name_col].strip() if (name_col >= 0 and len(row) > name_col) else ""
                disp_name = text_names.get(int(name_id), kind) if name_id.isdigit() else kind
                return {
                    "ok": True,
                    "kind_type": kind,
                    "name": disp_name,
                    "hidden": hidden,
                    "restart_required": True,
                }

        return {"ok": False, "error": f"Monster kind '{kind}' not found"}

    # ------------------------------------------------------------------
    # Hunting Grounds & Dungeons (mapinfoE + HuntMapInfo + GateInfoE)
    # ------------------------------------------------------------------
    def _read_table(self, rel_path: str) -> NDataTable | None:
        p = _resolve_readable(rel_path, self.server_dir, self.client_dir)
        if p is None:
            return None
        return NDataTable.parse(decode_luminary_text(p.read_bytes()))

    def list_hunting_grounds(self, query: str = "", hidden_only: bool = False) -> dict[str, Any]:
        mapinfo = self._read_table("Data/mapinfoE.txt")
        huntinfo = self._read_table("Data/HuntMapInfo.txt")
        gateinfo = self._read_table("Data/GateInfoE.txt")
        maptype = self._read_table("Data/MapTypeInfo.txt")
        if mapinfo is None or huntinfo is None or gateinfo is None:
            return {"ok": False, "error": "Map/Hunt/Gate NCR tables missing", "hunting_grounds": []}

        text_names = self._text_names()
        village_names = _load_village_names(self.server_dir, self.client_dir)
        with self._lock:
            stashed_hg = self._load_state()["hunting_grounds"]

        type_by_unique: dict[int, tuple[str, str]] = {}
        if maptype:
            mu_c = maptype.col_idx("mapunique")
            ms_c = maptype.col_idx("mapuniquestring")
            mn_c = maptype.col_idx("maptypename")
            for r in maptype.rows:
                if len(r) > max(mu_c, ms_c, mn_c) and r[mu_c].strip().isdigit():
                    type_by_unique[int(r[mu_c].strip())] = (r[ms_c].strip(), r[mn_c].strip())

        hunt_by_idx: dict[int, int] = {}
        hp_c = huntinfo.col_idx("ptext")
        hi_c = huntinfo.col_idx("mapindex")
        for r in huntinfo.rows:
            if len(r) > hi_c and r[hi_c].strip().isdigit():
                idx_val = int(r[hi_c].strip())
                pt = int(r[hp_c].strip()) if (hp_c >= 0 and len(r) > hp_c and r[hp_c].strip().isdigit()) else 0
                hunt_by_idx[idx_val] = pt

        gates_in_count: dict[int, int] = {}
        dst_c = gateinfo.col_idx("dstmapindex")
        if dst_c >= 0:
            for r in gateinfo.rows:
                if len(r) > dst_c and r[dst_c].strip().lstrip("-").isdigit():
                    di = int(r[dst_c].strip())
                    gates_in_count[di] = gates_in_count.get(di, 0) + 1

        mi_c = mapinfo.col_idx("mapindex")
        mn_c = mapinfo.col_idx("mapname")
        mu_c = mapinfo.col_idx("mapunique")
        vu_c = mapinfo.col_idx("villageunique")
        min_c = mapinfo.col_idx("minlevel")
        max_c = mapinfo.col_idx("maxlevel")
        bw_c = mapinfo.col_idx("blockwarp")

        q = query.strip().lower()
        entries: list[dict[str, Any]] = []
        hidden_total = 0
        total = 0

        for r in mapinfo.rows:
            if len(r) <= max(mi_c, mu_c, bw_c):
                continue
            if not r[mi_c].strip().isdigit():
                continue
            midx = int(r[mi_c].strip())
            if midx <= 0:
                continue
            vuniq = int(r[vu_c].strip()) if (vu_c >= 0 and len(r) > vu_c and r[vu_c].strip().isdigit()) else 0
            if vuniq > 0:
                continue  # skip villages in hunting ground list

            mname = r[mn_c].strip() if (mn_c >= 0 and len(r) > mn_c) else f"Map {midx}"
            muniq = int(r[mu_c].strip()) if r[mu_c].strip().isdigit() else 0
            tstr, tfolder = type_by_unique.get(muniq, ("", ""))
            min_lv = int(r[min_c].strip()) if (min_c >= 0 and len(r) > min_c and r[min_c].strip().isdigit()) else 0
            max_lv = int(r[max_c].strip()) if (max_c >= 0 and len(r) > max_c and r[max_c].strip().isdigit()) else 0
            block_warp = int(r[bw_c].strip()) if r[bw_c].strip().isdigit() else 0

            in_hunt = midx in hunt_by_idx
            in_gates = gates_in_count.get(midx, 0)
            is_stashed = str(midx) in stashed_hg
            is_hidden = is_stashed or (block_warp == 1 and not in_hunt and in_gates == 0)

            ptext_id = hunt_by_idx.get(midx, 0)
            hunt_txt = text_names.get(ptext_id, "") if ptext_id else ""
            disp_name = _resolve_map_display_name(midx, mname, vuniq, tfolder, hunt_txt, village_names)

            total += 1
            if is_hidden:
                hidden_total += 1
            if hidden_only and not is_hidden:
                continue
            if q and q not in str(midx) and q not in disp_name.lower() and q not in mname.lower() and q not in tfolder.lower():
                continue

            entries.append(
                {
                    "map_index": midx,
                    "name": disp_name,
                    "map_name": mname,
                    "map_unique": muniq,
                    "map_unique_string": tstr,
                    "map_folder": tfolder,
                    "min_level": min_lv,
                    "max_level": max_lv,
                    "block_warp": block_warp,
                    "in_hunt_list": in_hunt,
                    "incoming_gates": in_gates,
                    "stashed_gates": len((stashed_hg.get(str(midx)) or {}).get("gates", [])),
                    "hidden": is_hidden,
                }
            )

        return {
            "ok": True,
            "total": total,
            "hidden_total": hidden_total,
            "hunting_grounds": entries,
        }

    def set_hunting_ground_hidden(self, map_index: int, hidden: bool) -> dict[str, Any]:
        if map_index <= 0:
            return {"ok": False, "error": "map_index must be > 0"}

        with self._lock:
            mapinfo = self._read_table("Data/mapinfoE.txt")
            huntinfo = self._read_table("Data/HuntMapInfo.txt")
            gateinfo = self._read_table("Data/GateInfoE.txt")
            if mapinfo is None or huntinfo is None or gateinfo is None:
                return {"ok": False, "error": "Map/Hunt/Gate NCR tables missing"}

            mi_c = mapinfo.col_idx("mapindex")
            bw_c = mapinfo.col_idx("blockwarp")
            mn_c = mapinfo.col_idx("mapname")
            hi_c = huntinfo.col_idx("mapindex")
            dst_c = gateinfo.col_idx("dstmapindex")
            gu_c = gateinfo.col_idx("unique")

            map_row = next((r for r in mapinfo.rows if len(r) > mi_c and r[mi_c].strip() == str(map_index)), None)
            if map_row is None:
                return {"ok": False, "error": f"MapIndex {map_index} not found in mapinfoE.txt"}

            state = self._load_state()
            key = str(map_index)
            while len(map_row) <= bw_c:
                map_row.append("0")

            if hidden:
                hunt_rows = [r for r in huntinfo.rows if len(r) > hi_c and r[hi_c].strip() == str(map_index)]
                gate_rows = [r for r in gateinfo.rows if len(r) > dst_c and r[dst_c].strip() == str(map_index)]
                if key not in state["hunting_grounds"]:
                    state["hunting_grounds"][key] = {
                        "block_warp": map_row[bw_c].strip() or "0",
                        "hunt_rows": hunt_rows,
                        "gates": gate_rows,
                    }
                else:
                    # Merge any newly present hunt/gate rows if hidden again
                    existing = state["hunting_grounds"][key]
                    if hunt_rows and not existing.get("hunt_rows"):
                        existing["hunt_rows"] = hunt_rows
                    if gate_rows and not existing.get("gates"):
                        existing["gates"] = gate_rows

                map_row[bw_c] = "1"
                huntinfo.rows = [r for r in huntinfo.rows if not (len(r) > hi_c and r[hi_c].strip() == str(map_index))]
                gateinfo.rows = [r for r in gateinfo.rows if not (len(r) > dst_c and r[dst_c].strip() == str(map_index))]
            else:
                snap = state["hunting_grounds"].pop(key, None)
                map_row[bw_c] = str((snap or {}).get("block_warp", "0"))
                if snap:
                    existing_hunt = {r[hi_c].strip() for r in huntinfo.rows if len(r) > hi_c}
                    for hr in snap.get("hunt_rows", []):
                        if len(hr) > hi_c and hr[hi_c].strip() not in existing_hunt:
                            huntinfo.rows.append(hr)
                    existing_gates = {r[gu_c].strip() for r in gateinfo.rows if len(r) > gu_c}
                    for gr in snap.get("gates", []):
                        if len(gr) > gu_c and gr[gu_c].strip() not in existing_gates:
                            gateinfo.rows.append(gr)

            _sync_write_ncr("Data/mapinfoE.txt", mapinfo.to_text(), self.server_dir, self.client_dir, self.patch_dir)
            _sync_write_ncr("Data/HuntMapInfo.txt", huntinfo.to_text(), self.server_dir, self.client_dir, self.patch_dir)
            _sync_write_ncr("Data/GateInfoE.txt", gateinfo.to_text(), self.server_dir, self.client_dir, self.patch_dir)
            self._save_state(state)

            mname = map_row[mn_c].strip() if (mn_c >= 0 and len(map_row) > mn_c) else f"Map {map_index}"
            return {
                "ok": True,
                "map_index": map_index,
                "name": mname,
                "hidden": hidden,
                "restart_required": True,
            }


def read_map_header(map_path: Path) -> dict[str, Any] | None:
    """Parse binary cltMapHeader (first 156 bytes) of a Luminary .map file."""
    if not map_path.is_file():
        return None
    try:
        raw = map_path.read_bytes()[: MAP_HEADER_STRUCT.size]
        if len(raw) < MAP_HEADER_STRUCT.size:
            return None
        ver, uniq, _txt, _res0, mx, my, mtype, ts1, bweather, ts2 = MAP_HEADER_STRUCT.unpack_from(raw, 0)
        return {
            "version": int(ver),
            "unique": int(uniq),
            "width": int(mx),
            "height": int(my),
            "map_type": int(mtype),
            "tileset1": int(ts1),
            "tileset2": int(ts2),
            "weather": bool(bweather),
            "size_bytes": int(map_path.stat().st_size),
        }
    except Exception:
        return None


def _is_safe_map_relpath(rel_path: str) -> str | None:
    s = rel_path.strip().replace("\\", "/")
    if s.lower().startswith("map/"):
        s = s[4:]
    if not s or s.startswith("/") or ":" in s or ".." in s:
        return None
    if not s.lower().endswith(".map"):
        return None
    return s


class MapEditorManager:
    """Native cltMapEdit launcher/sync plus web map, dungeon & gate editor."""

    def __init__(
        self,
        server_dir: Path | None = None,
        client_dir: Path | None = None,
        patch_dir: Path | None = None,
    ) -> None:
        self._lock = threading.Lock()
        self.server_dir = server_dir or (RUNTIME_DIR / "GameServer")
        self.client_dir = client_dir or DEFAULT_CLIENT_DIR
        self.patch_dir = patch_dir or PATCH_DIR
        self._proc: subprocess.Popen[Any] | None = None
        self._active_map_file: str = ""
        self._started_at: float | None = None

    def _refresh_proc(self) -> None:
        if self._proc is not None and self._proc.poll() is not None:
            self._proc = None
            self._active_map_file = ""
            self._started_at = None

    def _first_map_file(self) -> str:
        """Returns a real map path relative to Map/, preferring MainMap.

        The editor was previously started with no map, so it fell back to a
        "Map\\MainMap.map" that does not exist and blocked on an error box.
        """
        base = self.client_dir / "Map"
        if not base.is_dir():
            base = self.server_dir / "Map"
        if not base.is_dir():
            return ""
        for preferred in ("MainMap/MainMap.map",):
            if (base / preferred).is_file():
                return preferred
        files = self._scan_map_files()
        return files[0] if files else ""

    def _scan_map_files(self) -> list[str]:
        base = self.client_dir / "Map"
        if not base.is_dir():
            base = self.server_dir / "Map"
        if not base.is_dir():
            return []
        return sorted(p.relative_to(base).as_posix() for p in base.rglob("*.map"))

    def get_status(self) -> dict[str, Any]:
        with self._lock:
            self._refresh_proc()
            running = self._proc is not None
            pid = self._proc.pid if running and self._proc else None
            active_file = self._active_map_file if running else ""
            started_at = self._started_at if running else None
        exe = self.client_dir / "Goonzu_Client.exe"
        files = self._scan_map_files()
        return {
            "ok": True,
            "running": running,
            "pid": pid,
            "map_file": active_file,
            "started_at": started_at,
            "client_exe_exists": exe.is_file(),
            "client_dir": str(self.client_dir),
            "map_files_count": len(files),
            "map_files": files,
        }

    def launch(self, map_file: str = "") -> dict[str, Any]:
        exe = self.client_dir / "Goonzu_Client.exe"
        if not exe.is_file():
            return {"ok": False, "error": f"Client binary not found: {exe}"}

        rel_map = ""
        if map_file.strip():
            safe = _is_safe_map_relpath(map_file)
            if not safe:
                return {"ok": False, "error": "Invalid map_file path"}
            target = self.client_dir / "Map" / safe
            if not target.is_file():
                return {"ok": False, "error": f"Map file not found: Map/{safe}"}
            rel_map = f"Map\\{safe.replace('/', '\\')}"
        else:
            # The editor needs a map path. Started bare it falls back to
            # "Map\\MainMap.map", which does not exist, so it blocks on a modal
            # error and looks like the editor never opened. Pick a real one.
            fallback = self._first_map_file()
            if fallback:
                rel_map = f"Map\\{fallback.replace('/', '\\')}"

        with self._lock:
            self._refresh_proc()
            if self._proc is not None:
                return {
                    "ok": False,
                    "error": f"Map Editor is already running (PID {self._proc.pid})",
                }
            cmd = [str(exe), "-mapedit"]
            if rel_map:
                cmd.append(rel_map)
            proc = subprocess.Popen(cmd, cwd=str(self.client_dir))
            self._proc = proc
            self._active_map_file = rel_map
            self._started_at = time.time()
        shown = rel_map[(len("Map\\") if rel_map.startswith("Map\\") else 0):].replace("\\", "/") if rel_map else "(none)"
        return {
            "ok": True,
            "pid": proc.pid,
            "map_file": shown,
            "message": f"Launched Luminary Map Editor (PID {proc.pid}, map {shown})",
        }

    def stop(self) -> dict[str, Any]:
        with self._lock:
            self._refresh_proc()
            if self._proc is None:
                return {"ok": False, "error": "Map Editor is not currently running"}
            pid = self._proc.pid
            try:
                self._proc.terminate()
                self._proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self._proc.kill()
            finally:
                self._proc = None
                self._active_map_file = ""
                self._started_at = None
        return {"ok": True, "pid": pid, "message": f"Stopped Map Editor (PID {pid})"}

    def sync_maps(self, direction: str = "client_to_server") -> dict[str, Any]:
        if direction not in ("client_to_server", "server_to_client"):
            return {"ok": False, "error": "direction must be client_to_server or server_to_client"}
        c_map = self.client_dir / "Map"
        s_map = self.server_dir / "Map"
        src_base = c_map if direction == "client_to_server" else s_map
        dst_base = s_map if direction == "client_to_server" else c_map
        if not src_base.is_dir():
            return {"ok": False, "error": f"Source Map directory missing: {src_base}"}

        same_tree = c_map.exists() and s_map.exists() and (os.path.realpath(c_map) == os.path.realpath(s_map))
        copied_srv = 0
        staged_patch = 0
        p_map = self.patch_dir / "Map"
        for src in sorted(src_base.rglob("*.map")):
            rel = src.relative_to(src_base)
            src_bytes = src.read_bytes()
            if not same_tree:
                dst = dst_base / rel
                if not dst.is_file() or dst.read_bytes() != src_bytes:
                    dst.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(src, dst)
                    copied_srv += 1
            pdst = p_map / rel
            if not pdst.is_file() or pdst.read_bytes() != src_bytes:
                pdst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, pdst)
                staged_patch += 1

        return {
            "ok": True,
            "direction": direction,
            "junction_shared": same_tree,
            "copied_files": copied_srv,
            "staged_patch_files": staged_patch,
        }

    def list_maps(self, query: str = "") -> dict[str, Any]:
        p_mi = _resolve_readable("Data/mapinfoE.txt", self.server_dir, self.client_dir)
        p_mt = _resolve_readable("Data/MapTypeInfo.txt", self.server_dir, self.client_dir)
        p_hi = _resolve_readable("Data/HuntMapInfo.txt", self.server_dir, self.client_dir)
        p_gi = _resolve_readable("Data/GateInfoE.txt", self.server_dir, self.client_dir)
        if not p_mi or not p_mt:
            return {"ok": False, "error": "Data/mapinfoE.txt or Data/MapTypeInfo.txt missing", "maps": []}

        mi = NDataTable.parse(decode_luminary_text(p_mi.read_bytes()))
        mt = NDataTable.parse(decode_luminary_text(p_mt.read_bytes()))
        hi = NDataTable.parse(decode_luminary_text(p_hi.read_bytes())) if p_hi else None
        gi = NDataTable.parse(decode_luminary_text(p_gi.read_bytes())) if p_gi else None

        type_map: dict[int, tuple[str, str]] = {}
        mu_c, ms_c, mn_c = mt.col_idx("mapunique"), mt.col_idx("mapuniquestring"), mt.col_idx("maptypename")
        for r in mt.rows:
            if len(r) > max(mu_c, ms_c, mn_c) and r[mu_c].strip().isdigit():
                type_map[int(r[mu_c].strip())] = (r[ms_c].strip(), r[mn_c].strip())

        hunt_names: dict[int, str] = {}
        if hi:
            text_names = _load_text_mgr_map(
                [
                    self.server_dir / "TextMgr" / "TextMgr_Text_ENG.ntx",
                    self.client_dir / "TextMgr" / "TextMgr_Text_ENG.ntx",
                ]
            )
            hp_c = hi.col_idx("ptext")
            hi_c = hi.col_idx("mapindex")
            for r in hi.rows:
                if len(r) > hi_c and r[hi_c].strip().isdigit():
                    m_i = int(r[hi_c].strip())
                    pt = int(r[hp_c].strip()) if (hp_c >= 0 and len(r) > hp_c and r[hp_c].strip().isdigit()) else 0
                    hunt_names[m_i] = text_names.get(pt, "") if pt else ""
        hunt_set: set[int] = set(hunt_names.keys())
        village_names = _load_village_names(self.server_dir, self.client_dir)

        gate_counts: dict[int, tuple[int, int]] = {}
        if gi:
            sc, dc = gi.col_idx("srcmapindex"), gi.col_idx("dstmapindex")
            for r in gi.rows:
                if len(r) > max(sc, dc):
                    if r[sc].strip().lstrip("-").isdigit():
                        s_i = int(r[sc].strip())
                        cur = gate_counts.get(s_i, (0, 0))
                        gate_counts[s_i] = (cur[0] + 1, cur[1])
                    if r[dc].strip().lstrip("-").isdigit():
                        d_i = int(r[dc].strip())
                        cur = gate_counts.get(d_i, (0, 0))
                        gate_counts[d_i] = (cur[0], cur[1] + 1)

        c_idx = mi.col_idx("mapindex")
        c_name = mi.col_idx("mapname")
        c_uniq = mi.col_idx("mapunique")
        c_vuniq = mi.col_idx("villageunique")
        c_parent = mi.col_idx("parentmap")
        c_min = mi.col_idx("minlevel")
        c_max = mi.col_idx("maxlevel")
        c_bw = mi.col_idx("blockwarp")
        c_enc = mi.col_idx("encountmap")
        c_pk = mi.col_idx("pkmap")
        c_inst = mi.col_idx("instance")
        c_ulim = mi.col_idx("userlimit")

        q = query.strip().lower()
        out: list[dict[str, Any]] = []
        for r in mi.rows:
            if len(r) <= max(c_idx, c_uniq) or not r[c_idx].strip().isdigit():
                continue
            midx = int(r[c_idx].strip())
            mname = r[c_name].strip() if c_name >= 0 and len(r) > c_name else ""
            muniq = int(r[c_uniq].strip()) if r[c_uniq].strip().isdigit() else 0
            tstr, folder = type_map.get(muniq, ("", ""))
            vuniq = int(r[c_vuniq].strip()) if (c_vuniq >= 0 and len(r) > c_vuniq and r[c_vuniq].strip().isdigit()) else 0
            parent = int(r[c_parent].strip()) if (c_parent >= 0 and len(r) > c_parent and r[c_parent].strip().isdigit()) else 0
            min_lv = int(r[c_min].strip()) if (c_min >= 0 and len(r) > c_min and r[c_min].strip().isdigit()) else 0
            max_lv = int(r[c_max].strip()) if (c_max >= 0 and len(r) > c_max and r[c_max].strip().isdigit()) else 0
            bw = int(r[c_bw].strip()) if (c_bw >= 0 and len(r) > c_bw and r[c_bw].strip().isdigit()) else 0
            enc = int(r[c_enc].strip()) if (c_enc >= 0 and len(r) > c_enc and r[c_enc].strip().isdigit()) else 0
            pk = int(r[c_pk].strip()) if (c_pk >= 0 and len(r) > c_pk and r[c_pk].strip().isdigit()) else 0
            inst = int(r[c_inst].strip()) if (c_inst >= 0 and len(r) > c_inst and r[c_inst].strip().isdigit()) else 0
            ulim = int(r[c_ulim].strip()) if (c_ulim >= 0 and len(r) > c_ulim and r[c_ulim].strip().isdigit()) else 0

            map_rel = f"{folder}/{folder}.map" if folder else ""
            map_hdr = None
            if map_rel:
                mp = _resolve_readable(f"Map/{map_rel}", self.client_dir, self.server_dir)
                if mp:
                    map_hdr = read_map_header(mp)

            disp_name = _resolve_map_display_name(
                midx, mname, vuniq, folder, hunt_names.get(midx, ""), village_names
            )

            if q and q not in str(midx) and q not in disp_name.lower() and q not in mname.lower() and q not in folder.lower() and q not in tstr.lower():
                continue

            g_out, g_in = gate_counts.get(midx, (0, 0))
            out.append(
                {
                    "map_index": midx,
                    "map_name": disp_name,
                    "raw_map_name": mname,
                    "map_unique": muniq,
                    "map_unique_string": tstr,
                    "map_folder": folder,
                    "map_file": map_rel if map_hdr else "",
                    "village_unique": vuniq,
                    "parent_map": parent,
                    "min_level": min_lv,
                    "max_level": max_lv,
                    "block_warp": bw,
                    "encount_map": enc,
                    "pk_map": pk,
                    "instance": inst,
                    "user_limit": ulim,
                    "in_hunt_list": midx in hunt_set,
                    "gates_out": g_out,
                    "gates_in": g_in,
                    "header": map_hdr,
                }
            )

        return {"ok": True, "maps": out, "map_files": self._scan_map_files()}

    def update_map_info(self, map_index: int, fields: dict[str, Any]) -> dict[str, Any]:
        p_mi = _resolve_readable("Data/mapinfoE.txt", self.server_dir, self.client_dir)
        if not p_mi:
            return {"ok": False, "error": "Data/mapinfoE.txt missing"}
        mi = NDataTable.parse(decode_luminary_text(p_mi.read_bytes()))
        mi_c = mi.col_idx("mapindex")
        row = next((r for r in mi.rows if len(r) > mi_c and r[mi_c].strip() == str(map_index)), None)
        if row is None:
            return {"ok": False, "error": f"MapIndex {map_index} not found"}

        editable = {
            "map_name": ("mapname", False),
            "min_level": ("minlevel", True),
            "max_level": ("maxlevel", True),
            "block_warp": ("blockwarp", True),
            "encount_map": ("encountmap", True),
            "pk_map": ("pkmap", True),
            "instance": ("instance", True),
            "user_limit": ("userlimit", True),
        }
        for key, (col_name, is_int) in editable.items():
            if key not in fields:
                continue
            ci = mi.col_idx(col_name)
            if ci < 0:
                continue
            while len(row) <= ci:
                row.append("0")
            if is_int:
                try:
                    row[ci] = str(max(0, int(fields[key])))
                except (TypeError, ValueError):
                    return {"ok": False, "error": f"{key} must be an integer"}
            else:
                val = str(fields[key]).replace("\t", " ").replace("\r", "").replace("\n", "").strip()
                if not val:
                    return {"ok": False, "error": "map_name cannot be empty"}
                row[ci] = val

        _sync_write_ncr("Data/mapinfoE.txt", mi.to_text(), self.server_dir, self.client_dir, self.patch_dir)
        return {"ok": True, "map_index": map_index, "restart_required": True}

    def list_gates(self, map_index: int | None = None) -> dict[str, Any]:
        p_gi = _resolve_readable("Data/GateInfoE.txt", self.server_dir, self.client_dir)
        if not p_gi:
            return {"ok": False, "error": "Data/GateInfoE.txt missing", "gates": []}
        gi = NDataTable.parse(decode_luminary_text(p_gi.read_bytes()))
        cols = {
            "unique": gi.col_idx("unique"),
            "txt_num": gi.col_idx("txtnum"),
            "fo_unique": gi.col_idx("founique"),
            "item_unique": gi.col_idx("itemunique"),
            "item_num": gi.col_idx("itemnum"),
            "src_map": gi.col_idx("srcmapindex"),
            "src_x": gi.col_idx("srcmapx"),
            "src_y": gi.col_idx("srcmapy"),
            "dst_map": gi.col_idx("dstmapindex"),
            "dst_x": gi.col_idx("dstmapx"),
            "dst_y": gi.col_idx("dstmapy"),
            "pk_area": gi.col_idx("pkareagate"),
        }
        desc_col = len(gi.headers) - 1
        # Build quick map_index -> English name lookup for translating Korean gate notes
        map_names: dict[int, str] = {}
        try:
            for m in self.list_maps().get("maps", []):
                map_names[int(m["map_index"])] = str(m["map_name"])
        except Exception:
            pass

        gates: list[dict[str, Any]] = []
        for r in gi.rows:
            if len(r) < 11 or not r[cols["unique"]].strip().isdigit():
                continue
            item = {
                k: int(r[idx].strip()) if (idx >= 0 and len(r) > idx and r[idx].strip().lstrip("-").isdigit()) else 0
                for k, idx in cols.items()
            }
            raw_desc = r[desc_col].strip() if len(r) > desc_col else ""
            item["desc"] = raw_desc
            if not raw_desc or _has_non_ascii(raw_desc):
                s_lbl = map_names.get(item["src_map"], f"Map #{item['src_map']}")
                d_lbl = map_names.get(item["dst_map"], f"Map #{item['dst_map']}")
                item["display_desc"] = f"{s_lbl} -> {d_lbl}"
            else:
                item["display_desc"] = raw_desc
            if map_index is not None and item["src_map"] != map_index and item["dst_map"] != map_index:
                continue
            gates.append(item)
        return {"ok": True, "gates": gates}

    def save_gate(self, gate: dict[str, Any]) -> dict[str, Any]:
        p_gi = _resolve_readable("Data/GateInfoE.txt", self.server_dir, self.client_dir)
        if not p_gi:
            return {"ok": False, "error": "Data/GateInfoE.txt missing"}
        gi = NDataTable.parse(decode_luminary_text(p_gi.read_bytes()))
        u_col = gi.col_idx("unique")

        try:
            raw_u = int(gate.get("unique") or 0)
            src_map = int(gate.get("src_map", 0))
            src_x = int(gate.get("src_x", 0))
            src_y = int(gate.get("src_y", 0))
            dst_map = int(gate.get("dst_map", 0))
            dst_x = int(gate.get("dst_x", 0))
            dst_y = int(gate.get("dst_y", 0))
            txt_num = int(gate.get("txt_num", 258))
            fo_unique = int(gate.get("fo_unique", 7023))
            item_unique = int(gate.get("item_unique", 0))
            item_num = int(gate.get("item_num", 0))
            pk_area = int(gate.get("pk_area", 0))
        except (TypeError, ValueError):
            return {"ok": False, "error": "Gate fields must be valid integers"}

        if src_map < 0 or dst_map < 0:
            return {"ok": False, "error": "src_map and dst_map must be >= 0"}
        desc = str(gate.get("desc", "")).replace("\t", " ").replace("\r", "").replace("\n", "").strip()

        if raw_u <= 0:
            existing_ids = [int(r[u_col].strip()) for r in gi.rows if len(r) > u_col and r[u_col].strip().isdigit()]
            raw_u = (max(existing_ids) + 1) if existing_ids else 700

        new_row = [
            str(raw_u),
            str(txt_num),
            str(fo_unique),
            str(item_unique),
            str(item_num),
            str(src_map),
            str(src_x),
            str(src_y),
            str(dst_map),
            str(dst_x),
            str(dst_y),
            str(pk_area),
            desc,
        ]

        replaced = False
        for idx, r in enumerate(gi.rows):
            if len(r) > u_col and r[u_col].strip() == str(raw_u):
                gi.rows[idx] = new_row
                replaced = True
                break
        if not replaced:
            gi.rows.append(new_row)

        _sync_write_ncr("Data/GateInfoE.txt", gi.to_text(), self.server_dir, self.client_dir, self.patch_dir)
        return {"ok": True, "unique": raw_u, "updated": replaced, "restart_required": True}

    def delete_gate(self, unique: int) -> dict[str, Any]:
        if unique <= 0:
            return {"ok": False, "error": "Invalid gate unique"}
        p_gi = _resolve_readable("Data/GateInfoE.txt", self.server_dir, self.client_dir)
        if not p_gi:
            return {"ok": False, "error": "Data/GateInfoE.txt missing"}
        gi = NDataTable.parse(decode_luminary_text(p_gi.read_bytes()))
        u_col = gi.col_idx("unique")
        before = len(gi.rows)
        gi.rows = [r for r in gi.rows if not (len(r) > u_col and r[u_col].strip() == str(unique))]
        if len(gi.rows) == before:
            return {"ok": False, "error": f"Gate #{unique} not found"}
        _sync_write_ncr("Data/GateInfoE.txt", gi.to_text(), self.server_dir, self.client_dir, self.patch_dir)
        return {"ok": True, "unique": unique, "restart_required": True}

    def clone_map(
        self,
        source_map_index: int,
        new_map_index: int,
        new_name: str,
        folder_name: str,
        min_level: int = 0,
        max_level: int = 0,
        hidden_by_default: bool = True,
    ) -> dict[str, Any]:
        clean_folder = re.sub(r"[^A-Za-z0-9_]", "", folder_name.strip())
        clean_name = new_name.replace("\t", " ").replace("\r", "").replace("\n", "").strip()
        if not clean_folder or not clean_name:
            return {"ok": False, "error": "new_name and folder_name (alphanumeric/underscore) are required"}
        if new_map_index <= 0 or new_map_index >= 500:
            return {"ok": False, "error": "new_map_index must be between 1 and 499"}

        p_mi = _resolve_readable("Data/mapinfoE.txt", self.server_dir, self.client_dir)
        p_mt = _resolve_readable("Data/MapTypeInfo.txt", self.server_dir, self.client_dir)
        if not p_mi or not p_mt:
            return {"ok": False, "error": "Data/mapinfoE.txt or Data/MapTypeInfo.txt missing"}

        mi = NDataTable.parse(decode_luminary_text(p_mi.read_bytes()))
        mt = NDataTable.parse(decode_luminary_text(p_mt.read_bytes()))
        mi_c = mi.col_idx("mapindex")
        mu_c = mi.col_idx("mapunique")
        mt_u, mt_s, mt_n = mt.col_idx("mapunique"), mt.col_idx("mapuniquestring"), mt.col_idx("maptypename")

        if any(len(r) > mi_c and r[mi_c].strip() == str(new_map_index) for r in mi.rows):
            return {"ok": False, "error": f"MapIndex {new_map_index} already exists"}

        src_row = next((r for r in mi.rows if len(r) > mi_c and r[mi_c].strip() == str(source_map_index)), None)
        if src_row is None:
            return {"ok": False, "error": f"Source MapIndex {source_map_index} not found"}

        src_uniq = int(src_row[mu_c].strip())
        src_folder = next((r[mt_n].strip() for r in mt.rows if len(r) > mt_n and r[mt_u].strip() == str(src_uniq)), "")
        if not src_folder:
            return {"ok": False, "error": f"Source MapUnique {src_uniq} has no MapTypeInfo folder"}
        src_map_file = _resolve_readable(f"Map/{src_folder}/{src_folder}.map", self.client_dir, self.server_dir)
        if not src_map_file:
            return {"ok": False, "error": f"Source .map missing: Map/{src_folder}/{src_folder}.map"}

        next_type_uniq = max(
            (int(r[mt_u].strip()) for r in mt.rows if len(r) > mt_u and r[mt_u].strip().isdigit()),
            default=224,
        ) + 1
        type_str = f"MAPTYPE_{clean_folder.upper()}"
        if any(len(r) > mt_s and r[mt_s].strip().lower() == type_str.lower() for r in mt.rows):
            return {"ok": False, "error": f"MapType {type_str} already exists"}

        # Copy .map file to client, server (if not shared junction), and patch_files
        map_bytes = src_map_file.read_bytes()
        rel_map = Path("Map") / clean_folder / f"{clean_folder}.map"
        for idx, base in enumerate((self.server_dir, self.client_dir, self.patch_dir)):
            if idx == 1 and not self.client_dir.exists():
                continue
            dst = base / rel_map
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(map_bytes)

        mt.rows.append([str(next_type_uniq), type_str, clean_folder])
        new_row = list(src_row)
        while len(new_row) < len(mi.headers):
            new_row.append("0")
        for col_name, val in (
            ("mapindex", str(new_map_index)),
            ("mapname", clean_name),
            ("mapunique", str(next_type_uniq)),
            ("villageunique", "0"),
            ("parentmap", "0"),
            ("minlevel", str(max(0, int(min_level)))),
            ("maxlevel", str(max(0, int(max_level)))),
            ("blockwarp", "1" if hidden_by_default else "0"),
        ):
            ci = mi.col_idx(col_name)
            if ci >= 0:
                new_row[ci] = val
        mi.rows.append(new_row)

        _sync_write_ncr("Data/MapTypeInfo.txt", mt.to_text(), self.server_dir, self.client_dir, self.patch_dir)
        _sync_write_ncr("Data/mapinfoE.txt", mi.to_text(), self.server_dir, self.client_dir, self.patch_dir)

        return {
            "ok": True,
            "map_index": new_map_index,
            "map_unique": next_type_uniq,
            "map_unique_string": type_str,
            "map_file": f"{clean_folder}/{clean_folder}.map",
            "hidden": hidden_by_default,
            "restart_required": True,
        }
