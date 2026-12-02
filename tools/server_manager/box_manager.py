"""Box drop-table & SelectBox editor for Luminary V2 Server Manager."""

from __future__ import annotations

from pathlib import Path
from typing import Any

from .config import RUNTIME_DIR
from .content_manager import DEFAULT_CLIENT_DIR, NDataTable, _resolve_readable, _sync_write_ncr
from .game_data import ItemCatalog, decode_luminary_text, encode_luminary_ncr_text
from .patch_server import PATCH_DIR


BOX_PROBABILITY_TOTAL = 10000

BOX_TYPE_LABELS: dict[int, str] = {
    0: "Unregistered",
    1: "Normal Box",
    2: "Amber Box",
    3: "Special Box",
}


class BoxDropManager:
    """Manage ServerData/Box/<uid>.txt, Data/BoxInfo.txt, Data/BoxUnique.txt, and GachaBox fallbacks."""

    def __init__(
        self,
        server_dir: Path | None = None,
        client_dir: Path | None = None,
        patch_dir: Path | None = None,
        item_catalog: ItemCatalog | None = None,
    ) -> None:
        self.server_dir = server_dir or (RUNTIME_DIR / "GameServer")
        self.client_dir = client_dir or DEFAULT_CLIENT_DIR
        self.patch_dir = patch_dir or PATCH_DIR
        self.items = item_catalog or ItemCatalog()

    def _box_dir(self) -> Path:
        return self.server_dir / "ServerData" / "Box"

    def _box_file_path(self, box_unique: int) -> Path:
        return self._box_dir() / f"{int(box_unique)}.txt"

    def _item_name(self, uid: int, fallback: str = "") -> str:
        if uid <= 0:
            return fallback or ""
        self.items.ensure_loaded()
        it = self.items.get_item(uid)
        if it and it.get("name"):
            return str(it["name"])
        return fallback or f"Item #{uid}"

    def _load_box_info_map(self) -> tuple[NDataTable | None, dict[int, tuple[int, str]]]:
        p = _resolve_readable("Data/BoxInfo.txt", self.server_dir, self.client_dir)
        if p is None:
            return None, {}
        tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
        out: dict[int, tuple[int, str]] = {}
        for row in tbl.rows:
            if not row or not row[0].strip().isdigit():
                continue
            uid = int(row[0].strip())
            btype = int(row[1].strip()) if len(row) > 1 and row[1].strip().lstrip("-").isdigit() else 1
            raw_name = row[2].strip() if len(row) > 2 else ""
            out[uid] = (btype, raw_name)
        return tbl, out

    def _load_box_unique_map(self) -> tuple[NDataTable | None, dict[int, tuple[int, int]]]:
        p = _resolve_readable("Data/BoxUnique.txt", self.server_dir, self.client_dir)
        if p is None:
            return None, {}
        tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
        out: dict[int, tuple[int, int]] = {}
        for row in tbl.rows:
            if len(row) < 3 or not row[0].strip().isdigit():
                continue
            uid = int(row[0].strip())
            p1 = int(row[1].strip()) if row[1].strip().isdigit() else 0
            p2 = int(row[2].strip()) if row[2].strip().isdigit() else 0
            if uid > 0 and p1 > 0 and p2 > 0:
                out[uid] = (p1, p2)
        return tbl, out

    def _load_gacha_map(self) -> dict[int, list[int]]:
        p = _resolve_readable("Data/GachaBox.txt", self.server_dir, self.client_dir)
        if p is None:
            return {}
        tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
        out: dict[int, list[int]] = {}
        for row in tbl.rows:
            if not row or not row[0].strip().isdigit():
                continue
            uid = int(row[0].strip())
            items: list[int] = []
            for cell in row[1:14]:
                s = cell.strip()
                if s.isdigit() and int(s) > 0:
                    items.append(int(s))
            if uid > 0 and items:
                out[uid] = items
        return out

    def _load_item_type_boxes(self) -> dict[int, dict[str, Any]]:
        out: dict[int, dict[str, Any]] = {}
        for rel in ("Item/Data/ItemTypeBoxE.txt", "Item/Data/ItemTypeItemBoxE.txt"):
            p = _resolve_readable(rel, self.server_dir, self.client_dir)
            if p is None:
                continue
            tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
            hdrs = [h.strip().lower() for h in tbl.headers]
            uid_col = hdrs.index("unique") if "unique" in hdrs else 0
            name_col = hdrs.index("name") if "name" in hdrs else 1
            atb_col = hdrs.index("atb") if "atb" in hdrs else -1
            for row in tbl.rows:
                if len(row) <= uid_col or not row[uid_col].strip().isdigit():
                    continue
                uid = int(row[uid_col].strip())
                raw_name = row[name_col].strip() if len(row) > name_col else ""
                atb = row[atb_col].strip() if atb_col >= 0 and len(row) > atb_col else ""
                out[uid] = {
                    "raw_name": raw_name,
                    "atb": atb,
                    "is_premium": "ITEMINFOATB_ITEMMALL" in atb,
                    "item_file": rel,
                }
        return out

    def _read_custom_entries(self, box_unique: int) -> list[dict[str, Any]]:
        p = self._box_file_path(box_unique)
        if not p.is_file():
            return []
        tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
        entries: list[dict[str, Any]] = []
        for row in tbl.rows:
            if not row or not row[0].strip().isdigit():
                continue
            item_u = int(row[0].strip())
            min_n = int(row[1].strip()) if len(row) > 1 and row[1].strip().isdigit() else 1
            max_n = int(row[2].strip()) if len(row) > 2 and row[2].strip().isdigit() else min_n
            use_d = int(row[3].strip()) if len(row) > 3 and row[3].strip().isdigit() else 0
            prob = int(row[4].strip()) if len(row) > 4 and row[4].strip().isdigit() else 0
            notice = int(row[5].strip()) if len(row) > 5 and row[5].strip().isdigit() else 0
            entries.append(
                {
                    "item_unique": item_u,
                    "item_name": self._item_name(item_u),
                    "min_num": max(1, min_n),
                    "max_num": max(max(1, min_n), max_n),
                    "use_date": max(0, use_d),
                    "probability": max(0, prob),
                    "can_notice": 1 if notice else 0,
                }
            )
        return entries

    def _gacha_fallback_entries(self, item_uniques: list[int]) -> list[dict[str, Any]]:
        if not item_uniques:
            return []
        n = len(item_uniques)
        base = BOX_PROBABILITY_TOTAL // n
        rem = BOX_PROBABILITY_TOTAL - (base * n)
        entries: list[dict[str, Any]] = []
        for idx, uid in enumerate(item_uniques):
            prob = base + (rem if idx == n - 1 else 0)
            entries.append(
                {
                    "item_unique": uid,
                    "item_name": self._item_name(uid),
                    "min_num": 1,
                    "max_num": 1,
                    "use_date": 0,
                    "probability": prob,
                    "can_notice": 0,
                }
            )
        return entries

    def list_boxes(self, query: str = "", box_filter: str = "all") -> dict[str, Any]:
        """List all box items merged with BoxInfo, GachaBox, BoxUnique, and ServerData/Box/*.txt."""
        self.items.ensure_loaded()
        _, box_info = self._load_box_info_map()
        _, select_map = self._load_box_unique_map()
        gacha_map = self._load_gacha_map()
        item_boxes = self._load_item_type_boxes()

        custom_files: dict[int, Path] = {}
        bdir = self._box_dir()
        if bdir.is_dir():
            for fp in bdir.glob("*.txt"):
                if fp.stem.isdigit():
                    custom_files[int(fp.stem)] = fp

        all_uniques = sorted(set(item_boxes) | set(box_info) | set(select_map) | set(gacha_map) | set(custom_files))
        q = query.strip().lower()
        flt = box_filter.strip().lower() or "all"

        boxes: list[dict[str, Any]] = []
        counts = {"all": 0, "configured": 0, "missing": 0, "premium": 0, "gacha": 0, "select": 0}

        for uid in all_uniques:
            ib = item_boxes.get(uid, {})
            bi = box_info.get(uid)
            btype = bi[0] if bi else (1 if uid in gacha_map else 0)
            is_premium = bool(ib.get("is_premium", False))
            raw_name = str(ib.get("raw_name") or (bi[1] if bi else "") or "")
            name = self._item_name(uid, raw_name)

            custom_entries = self._read_custom_entries(uid) if uid in custom_files else []
            if custom_entries:
                source = "custom"
                entry_count = len(custom_entries)
                total_prob = sum(e["probability"] for e in custom_entries)
            elif uid in select_map:
                source = "select"
                entry_count = 2
                total_prob = BOX_PROBABILITY_TOTAL
            elif uid in gacha_map:
                source = "gacha"
                entry_count = len(gacha_map[uid])
                total_prob = BOX_PROBABILITY_TOTAL
            else:
                source = "none"
                entry_count = 0
                total_prob = 0

            counts["all"] += 1
            if source != "none":
                counts["configured"] += 1
            else:
                counts["missing"] += 1
            if is_premium:
                counts["premium"] += 1
            if source == "gacha":
                counts["gacha"] += 1
            if source == "select":
                counts["select"] += 1

            if flt == "configured" and source == "none":
                continue
            if flt == "missing" and source != "none":
                continue
            if flt == "premium" and not is_premium:
                continue
            if flt == "gacha" and source != "gacha":
                continue
            if flt == "select" and source != "select":
                continue

            if q and q not in str(uid) and q not in name.lower() and q not in raw_name.lower():
                continue

            boxes.append(
                {
                    "unique": uid,
                    "name": name,
                    "is_premium": is_premium,
                    "box_type": btype,
                    "box_type_label": BOX_TYPE_LABELS.get(btype, f"Type {btype}"),
                    "source": source,
                    "entry_count": entry_count,
                    "total_probability": total_prob,
                    "has_custom_file": uid in custom_files,
                }
            )

        return {"ok": True, "boxes": boxes, "counts": counts}

    def get_box_detail(self, box_unique: int) -> dict[str, Any]:
        """Return full metadata, drop entries, and SelectBox options for one box."""
        if box_unique <= 0:
            return {"ok": False, "error": "Invalid box_unique"}
        self.items.ensure_loaded()
        _, box_info = self._load_box_info_map()
        _, select_map = self._load_box_unique_map()
        gacha_map = self._load_gacha_map()
        item_boxes = self._load_item_type_boxes()

        ib = item_boxes.get(box_unique, {})
        bi = box_info.get(box_unique)
        btype = bi[0] if bi else (1 if box_unique in gacha_map else 0)
        name = self._item_name(box_unique, str(ib.get("raw_name") or (bi[1] if bi else "") or ""))

        custom_entries = self._read_custom_entries(box_unique)
        gacha_items = gacha_map.get(box_unique, [])
        select_pair = select_map.get(box_unique)

        if custom_entries:
            source = "custom"
            entries = custom_entries
        elif select_pair:
            source = "select"
            entries = []
        elif gacha_items:
            source = "gacha"
            entries = self._gacha_fallback_entries(gacha_items)
        else:
            source = "none"
            entries = []

        select_options: list[dict[str, Any]] = []
        if select_pair:
            for opt_uid in select_pair:
                select_options.append({"item_unique": opt_uid, "item_name": self._item_name(opt_uid)})

        return {
            "ok": True,
            "box": {
                "unique": box_unique,
                "name": name,
                "is_premium": bool(ib.get("is_premium", False)),
                "box_type": btype,
                "box_type_label": BOX_TYPE_LABELS.get(btype, f"Type {btype}"),
                "source": source,
                "in_box_info": bi is not None,
                "has_custom_file": self._box_file_path(box_unique).is_file(),
                "entries": entries,
                "select_options": select_options,
            },
        }

    def save_box_table(
        self,
        box_unique: int,
        entries: list[dict[str, Any]],
        box_type: int = 1,
    ) -> dict[str, Any]:
        """Validate and save ServerData/Box/<uid>.txt and ensure Data/BoxInfo.txt registration."""
        if box_unique <= 0:
            return {"ok": False, "error": "box_unique must be positive"}
        if box_type not in (1, 2, 3):
            return {"ok": False, "error": "box_type must be 1 (Normal), 2 (Amber), or 3 (Special)"}
        if not entries:
            return {"ok": False, "error": "Drop table must contain at least one item"}

        normalized: list[dict[str, int]] = []
        total_prob = 0
        for idx, raw in enumerate(entries, start=1):
            try:
                item_u = int(raw.get("item_unique", 0))
                min_n = int(raw.get("min_num", 1))
                max_n = int(raw.get("max_num", min_n))
                use_d = int(raw.get("use_date", 0))
                prob = int(raw.get("probability", 0))
                notice = 1 if int(raw.get("can_notice", 0)) else 0
            except (TypeError, ValueError):
                return {"ok": False, "error": f"Row {idx} contains invalid integer values"}
            if item_u <= 0:
                return {"ok": False, "error": f"Row {idx}: item_unique must be positive"}
            if min_n < 1 or max_n < min_n:
                return {"ok": False, "error": f"Row {idx}: invalid quantity range ({min_n}..{max_n})"}
            if use_d < 0:
                return {"ok": False, "error": f"Row {idx}: use_date cannot be negative"}
            if prob <= 0:
                return {"ok": False, "error": f"Row {idx}: probability must be > 0"}
            total_prob += prob
            normalized.append(
                {
                    "item_unique": item_u,
                    "min_num": min_n,
                    "max_num": max_n,
                    "use_date": use_d,
                    "probability": prob,
                    "can_notice": notice,
                }
            )

        if total_prob != BOX_PROBABILITY_TOTAL:
            return {
                "ok": False,
                "error": f"Total probability must equal {BOX_PROBABILITY_TOTAL} (100.00%), got {total_prob}",
            }

        lines = [
            f"BoxDropTable\t{box_unique}",
            "<Data>",
            "ItemUnique\tMinNum\tMaxNum\tItemUseDate\tProbability\tCanNotice",
        ]
        for e in normalized:
            lines.append(
                f"{e['item_unique']}\t{e['min_num']}\t{e['max_num']}\t{e['use_date']}\t{e['probability']}\t{e['can_notice']}"
            )
        lines.append("<End>")
        text = "\r\n".join(lines) + "\r\n"

        out_path = self._box_file_path(box_unique)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        tmp = out_path.with_name(out_path.name + ".tmp")
        tmp.write_bytes(encode_luminary_ncr_text(text))
        tmp.replace(out_path)

        # Ensure Data/BoxInfo.txt has this box registered with requested box_type
        box_info_updated = False
        tbl, info_map = self._load_box_info_map()
        if tbl is not None:
            existing = info_map.get(box_unique)
            box_name = self._item_name(box_unique, f"Box {box_unique}")
            if existing is None:
                tbl.rows.append([str(box_unique), str(box_type), box_name])
                _sync_write_ncr("Data/BoxInfo.txt", tbl.to_text(), self.server_dir, self.client_dir, self.patch_dir)
                box_info_updated = True
            elif existing[0] != box_type:
                for row in tbl.rows:
                    if row and row[0].strip().isdigit() and int(row[0].strip()) == box_unique:
                        while len(row) < 3:
                            row.append("")
                        row[1] = str(box_type)
                        if not row[2].strip():
                            row[2] = box_name
                        break
                _sync_write_ncr("Data/BoxInfo.txt", tbl.to_text(), self.server_dir, self.client_dir, self.patch_dir)
                box_info_updated = True

        return {
            "ok": True,
            "box_unique": box_unique,
            "entry_count": len(normalized),
            "total_probability": total_prob,
            "path": str(out_path),
            "box_info_updated": box_info_updated,
        }

    def delete_box_table(self, box_unique: int) -> dict[str, Any]:
        """Delete custom ServerData/Box/<uid>.txt drop table if present."""
        if box_unique <= 0:
            return {"ok": False, "error": "Invalid box_unique"}
        p = self._box_file_path(box_unique)
        if not p.is_file():
            return {"ok": False, "error": f"No custom drop table file for box #{box_unique}"}
        p.unlink()
        return {"ok": True, "box_unique": box_unique}

    def save_select_box(self, box_unique: int, item1: int, item2: int) -> dict[str, Any]:
        """Add or update a 2-option SelectBox row in Data/BoxUnique.txt."""
        if box_unique <= 0 or item1 <= 0 or item2 <= 0:
            return {"ok": False, "error": "box_unique, item1, and item2 must all be positive integers"}
        tbl, _ = self._load_box_unique_map()
        if tbl is None:
            return {"ok": False, "error": "Data/BoxUnique.txt not found"}
        updated = False
        for row in tbl.rows:
            if row and row[0].strip().isdigit() and int(row[0].strip()) == box_unique:
                while len(row) < 3:
                    row.append("0")
                row[1] = str(item1)
                row[2] = str(item2)
                updated = True
                break
        if not updated:
            tbl.rows.append([str(box_unique), str(item1), str(item2)])
        written = _sync_write_ncr("Data/BoxUnique.txt", tbl.to_text(), self.server_dir, self.client_dir, self.patch_dir)
        return {
            "ok": True,
            "box_unique": box_unique,
            "item1": item1,
            "item2": item2,
            "written_paths": written,
        }
