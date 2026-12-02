"""Item stat editor for Luminary V2 Item/Data/ItemType*E.txt NCR tables."""

from __future__ import annotations

from pathlib import Path
from typing import Any

from .config import RUNTIME_DIR
from .content_manager import DEFAULT_CLIENT_DIR, NDataTable, _resolve_readable, _sync_write_ncr
from .game_data import ItemCatalog, decode_luminary_text
from .patch_server import PATCH_DIR


ITEM_TYPE_REGISTRY: tuple[dict[str, str], ...] = (
    # Premium / Costumes
    {"file": "ItemTypePremiumE.txt", "category": "Premium / Costumes", "label": "Premium Items"},
    {"file": "ItemTypeDressE.txt", "category": "Premium / Costumes", "label": "Dresses / Suits"},
    {"file": "ItemTypeAvatarDressE.txt", "category": "Premium / Costumes", "label": "Avatar Dresses"},
    {"file": "ItemTypeHatE.txt", "category": "Premium / Costumes", "label": "Hats"},
    {"file": "ItemTypeAvatarHatE.txt", "category": "Premium / Costumes", "label": "Avatar Hats"},
    {"file": "ItemTypeMantleE.txt", "category": "Premium / Costumes", "label": "Cloaks / Mantles"},
    {"file": "ItemTypeAvatarMantleE.txt", "category": "Premium / Costumes", "label": "Avatar Mantles"},
    # Weapons
    {"file": "ItemTypeSwordE.txt", "category": "Weapons", "label": "Swords"},
    {"file": "ItemTypeSpearE.txt", "category": "Weapons", "label": "Spears"},
    {"file": "ItemTypeAxeE.txt", "category": "Weapons", "label": "Axes"},
    {"file": "ItemTypeBowE.txt", "category": "Weapons", "label": "Bows"},
    {"file": "ItemTypeGunE.txt", "category": "Weapons", "label": "Guns"},
    {"file": "ItemTypeStaffE.txt", "category": "Weapons", "label": "Staves / Canes"},
    # Armor
    {"file": "ItemTypeArmourE.txt", "category": "Armor", "label": "Armors"},
    {"file": "ItemTypeHelmetE.txt", "category": "Armor", "label": "Helmets"},
    {"file": "ItemTypeBeltE.txt", "category": "Armor", "label": "Belts"},
    {"file": "ItemTypeShoesE.txt", "category": "Armor", "label": "Shoes"},
    # Accessories
    {"file": "ItemTypeRingE.txt", "category": "Accessories", "label": "Rings"},
    {"file": "ItemTypeAvatarRingE.txt", "category": "Accessories", "label": "Avatar Rings"},
    {"file": "ItemTypeNeckE.txt", "category": "Accessories", "label": "Necklaces"},
    {"file": "ItemTypeAvatarNeckE.txt", "category": "Accessories", "label": "Avatar Necklaces"},
    {"file": "ItemTypeBagE.txt", "category": "Accessories", "label": "Bags"},
    {"file": "ItemTypeCrystalE.txt", "category": "Accessories", "label": "Crystals"},
    # Consumables & Other
    {"file": "ItemTypeDollE.txt", "category": "Consumables & Other", "label": "Dolls"},
    {"file": "ItemTypeScrollE.txt", "category": "Consumables & Other", "label": "Scrolls"},
    {"file": "ItemTypeAnimalE.txt", "category": "Consumables & Other", "label": "Mounts / Animals"},
    {"file": "ItemTypeSoulGuardE.txt", "category": "Consumables & Other", "label": "Soul Guards"},
    {"file": "ItemTypeTicketE.txt", "category": "Consumables & Other", "label": "Tickets"},
    {"file": "ItemTypeFoodE.txt", "category": "Consumables & Other", "label": "Food"},
    {"file": "ItemTypeHealE.txt", "category": "Consumables & Other", "label": "Medicine / Heal"},
    {"file": "ItemTypeBookE.txt", "category": "Consumables & Other", "label": "Books"},
    {"file": "ItemTypeBoxE.txt", "category": "Consumables & Other", "label": "Boxes"},
    {"file": "ItemTypeEtcE.txt", "category": "Consumables & Other", "label": "Etc"},
)

REGISTRY_BY_FILE: dict[str, dict[str, str]] = {e["file"]: e for e in ITEM_TYPE_REGISTRY}
PREMIUM_DEFAULT_FILES = {
    "ItemTypePremiumE.txt",
    "ItemTypeDressE.txt",
    "ItemTypeAvatarDressE.txt",
    "ItemTypeHatE.txt",
    "ItemTypeAvatarHatE.txt",
    "ItemTypeMantleE.txt",
    "ItemTypeAvatarMantleE.txt",
    "ItemTypeAvatarRingE.txt",
    "ItemTypeAvatarNeckE.txt",
}

STAT_KEYWORDS = (
    "mindamage", "maxdamage", "attackdelay", "ac", "movespeed", "durability", "usedate",
    "minusedate", "maxusedate", "str", "dex", "life", "mag", "wis", "luk", "hnd",
    "addstr", "adddex", "addvit", "addint", "addluk", "addwis", "addhnd",
    "incskilltype", "incskillunique", "incskillamount", "minskillamt", "maxskillamt",
    "defene", "defenr", "attacke", "attackr", "grade", "weight", "luck", "hungry",
    "ability", "maxability", "dur", "maglimit", "period", "limitlevel",
    "crystaltype", "minvalue", "maxvalue", "typerate",
)

REQ_KEYWORDS = (
    "condition", "level", "skill", "needrank", "man", "woman", "child", "hnd",
    "makeskill", "makeskilllevel", "makeppbt", "incpbt", "itemsexpro", "buse",
    "decdur", "use", "avilitytype",
)

PREVIEW_COLS = (
    "AC", "MinDamage", "MaxDamage", "Durability", "Usedate", "UseDate",
    "STR", "Dex", "Life", "Mag", "Wis", "Luk", "AddStr", "AddDex",
    "AddVit", "AddInt", "AddLuk", "AddWis", "IncSkillAmount", "MoveSpeed",
)

KNOWN_ATB_FLAGS: tuple[str, ...] = (
    "ITEMINFOATB_ITEMMALL",
    "ITEMINFOATB_NOTTRADE",
    "ITEMINFOATB_NOTDAILYQUEST",
    "ITEMINFOATB_NOTWENNYOLDMAN",
    "ITEMINFOATB_FIRSTACTION",
    "ITEMINFOATB_NOTSHOW_MARKETCONFITIONS",
    "ITEMINFOATB_ITEM_ABILITY",
    "ITEMINFOATB_ITEM_UNIONEQUIP",
)


def _display_col_name(raw_header: str, col_idx: int, all_headers: list[str], file_name: str) -> str:
    h = raw_header.strip() or f"Col_{col_idx}"
    # ItemTypeAvatarRingE.txt has a historic duplicate "AddLuk" at col 22 instead of AddHnd
    if file_name.lower() == "itemtypeavatarringe.txt" and h.lower() == "addluk":
        prior_same = sum(1 for x in all_headers[:col_idx] if x.strip().lower() == "addluk")
        if prior_same == 1:
            return "AddHnd (raw: AddLuk)"
    count_same = sum(1 for x in all_headers if x.strip().lower() == h.lower())
    if count_same > 1:
        return f"{h} (col {col_idx})"
    return h


def _classify_column(header: str, file_name: str) -> tuple[str, str, bool]:
    low = header.strip().lower()
    if low == "unique":
        return "meta", "number", False
    if low == "atb":
        return "meta", "flags", True
    if any(low == k or low.startswith(k) for k in STAT_KEYWORDS):
        if low in ("incskilltype", "avilitytype") or low.startswith("crystaltype"):
            return "stat", "text", True
        return "stat", "number", True
    if any(low == k or low.startswith(k) for k in REQ_KEYWORDS):
        if low in ("skill", "adapt", "function"):
            return "requirement", "text", True
        return "requirement", "number", True
    if low in ("name", "namee", "namek", "namej", "code", "iconcode", "armcode", "showlist", "explain"):
        return "meta", "text", True
    return "advanced", "text", True


class ItemStatEditor:
    """Browse and edit stats/attributes of items across Item/Data/ItemType*E.txt."""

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

    def _load_table(self, file_name: str) -> tuple[str, NDataTable] | tuple[None, None]:
        rel = f"Item/Data/{file_name}"
        p = _resolve_readable(rel, self.server_dir, self.client_dir)
        if p is None:
            return None, None
        tbl = NDataTable.parse(decode_luminary_text(p.read_bytes()))
        return rel, tbl

    def _display_name(self, uid: int, fallback: str) -> str:
        self.items.ensure_loaded()
        it = self.items.get_item(uid)
        if it and it.get("name"):
            return str(it["name"])
        return fallback or f"Item #{uid}"

    def list_files(self) -> dict[str, Any]:
        """Return all registered ItemType files with live row counts."""
        files: list[dict[str, Any]] = []
        categories: list[str] = []
        for entry in ITEM_TYPE_REGISTRY:
            fn = entry["file"]
            _, tbl = self._load_table(fn)
            if tbl is None:
                continue
            cat = entry["category"]
            if cat not in categories:
                categories.append(cat)
            row_count = sum(1 for r in tbl.rows if r and r[0].strip().isdigit())
            files.append(
                {
                    "file": fn,
                    "category": cat,
                    "label": entry["label"],
                    "row_count": row_count,
                }
            )
        return {"ok": True, "files": files, "categories": categories}

    def list_items(
        self,
        query: str = "",
        file_name: str = "",
        category: str = "",
        premium_only: bool = False,
        limit: int = 150,
    ) -> dict[str, Any]:
        """List editable items filtered by query, file, category, and premium flag."""
        self.items.ensure_loaded()
        q = query.strip().lower()
        target_files = [
            e for e in ITEM_TYPE_REGISTRY
            if (not file_name or e["file"] == file_name)
            and (not category or e["category"] == category)
        ]

        results: list[dict[str, Any]] = []
        for entry in target_files:
            fn = entry["file"]
            _, tbl = self._load_table(fn)
            if tbl is None:
                continue
            hdrs = tbl.headers
            low_hdrs = [h.strip().lower() for h in hdrs]
            uid_col = low_hdrs.index("unique") if "unique" in low_hdrs else 0
            name_col = low_hdrs.index("namee") if "namee" in low_hdrs else (low_hdrs.index("name") if "name" in low_hdrs else 1)
            atb_col = low_hdrs.index("atb") if "atb" in low_hdrs else -1
            preview_idx = [(h, low_hdrs.index(h.lower())) for h in PREVIEW_COLS if h.lower() in low_hdrs]

            for row in tbl.rows:
                if len(row) <= uid_col or not row[uid_col].strip().isdigit():
                    continue
                uid = int(row[uid_col].strip())
                raw_name = row[name_col].strip() if len(row) > name_col else ""
                name = self._display_name(uid, raw_name)
                atb = row[atb_col].strip() if atb_col >= 0 and len(row) > atb_col else ""
                is_premium = ("ITEMINFOATB_ITEMMALL" in atb) or (fn in PREMIUM_DEFAULT_FILES)
                if premium_only and not is_premium:
                    continue
                if q and q not in str(uid) and q not in name.lower() and q not in raw_name.lower():
                    continue

                stats_preview: list[str] = []
                for label, cidx in preview_idx:
                    if cidx < len(row):
                        v = row[cidx].strip()
                        if v and v not in ("0", "NULL"):
                            stats_preview.append(f"{label}={v}")
                    if len(stats_preview) >= 4:
                        break

                results.append(
                    {
                        "unique": uid,
                        "name": name,
                        "file": fn,
                        "category": entry["category"],
                        "label": entry["label"],
                        "is_premium": is_premium,
                        "atb": atb,
                        "stats_preview": ", ".join(stats_preview) if stats_preview else "—",
                    }
                )
                if len(results) >= limit:
                    return {"ok": True, "items": results, "truncated": True}

        return {"ok": True, "items": results, "truncated": False}

    def get_item(self, unique: int, file_name: str = "") -> dict[str, Any]:
        """Return full column-indexed detail for one item."""
        if unique <= 0:
            return {"ok": False, "error": "Invalid item unique ID"}
        candidates = [e["file"] for e in ITEM_TYPE_REGISTRY if not file_name or e["file"] == file_name]
        for fn in candidates:
            rel, tbl = self._load_table(fn)
            if tbl is None:
                continue
            low_hdrs = [h.strip().lower() for h in tbl.headers]
            uid_col = low_hdrs.index("unique") if "unique" in low_hdrs else 0
            name_col = low_hdrs.index("namee") if "namee" in low_hdrs else (low_hdrs.index("name") if "name" in low_hdrs else 1)
            for row in tbl.rows:
                if len(row) <= uid_col or not row[uid_col].strip().isdigit():
                    continue
                if int(row[uid_col].strip()) != unique:
                    continue
                raw_name = row[name_col].strip() if len(row) > name_col else ""
                name = self._display_name(unique, raw_name)
                columns: list[dict[str, Any]] = []
                for cidx, raw_hdr in enumerate(tbl.headers):
                    val = row[cidx] if cidx < len(row) else ""
                    group, input_type, editable = _classify_column(raw_hdr, fn)
                    disp = _display_col_name(raw_hdr, cidx, tbl.headers, fn)
                    columns.append(
                        {
                            "col_index": cidx,
                            "header": raw_hdr,
                            "label": disp,
                            "value": val,
                            "group": group,
                            "input_type": input_type,
                            "editable": editable,
                        }
                    )
                meta = REGISTRY_BY_FILE.get(fn, {})
                return {
                    "ok": True,
                    "item": {
                        "unique": unique,
                        "name": name,
                        "file": fn,
                        "rel_path": rel,
                        "category": meta.get("category", ""),
                        "label": meta.get("label", fn),
                        "known_atb_flags": list(KNOWN_ATB_FLAGS),
                        "columns": columns,
                    },
                }
        return {"ok": False, "error": f"Item #{unique} not found"}

    def save_item(
        self,
        unique: int,
        file_name: str,
        updates: list[dict[str, Any]],
    ) -> dict[str, Any]:
        """Update exact col_index cells for an item and sync NCR table to server, client, and patch."""
        if unique <= 0 or not file_name:
            return {"ok": False, "error": "unique and file_name are required"}
        if file_name not in REGISTRY_BY_FILE:
            return {"ok": False, "error": f"Unsupported item table '{file_name}'"}
        if not updates:
            return {"ok": False, "error": "No updates provided"}

        rel, tbl = self._load_table(file_name)
        if tbl is None or rel is None:
            return {"ok": False, "error": f"Item table '{file_name}' not found"}

        low_hdrs = [h.strip().lower() for h in tbl.headers]
        uid_col = low_hdrs.index("unique") if "unique" in low_hdrs else 0

        target_row: list[str] | None = None
        for row in tbl.rows:
            if len(row) > uid_col and row[uid_col].strip().isdigit() and int(row[uid_col].strip()) == unique:
                target_row = row
                break
        if target_row is None:
            return {"ok": False, "error": f"Item #{unique} not found in {file_name}"}

        while len(target_row) < len(tbl.headers):
            target_row.append("")

        for upd in updates:
            try:
                cidx = int(upd.get("col_index", -1))
            except (TypeError, ValueError):
                return {"ok": False, "error": "Invalid col_index"}
            if cidx < 0 or cidx >= len(tbl.headers):
                return {"ok": False, "error": f"col_index {cidx} out of range (0..{len(tbl.headers) - 1})"}
            if cidx == uid_col:
                continue
            val = str(upd.get("value", "")).replace("\t", " ").replace("\r", "").replace("\n", "")
            _, input_type, _ = _classify_column(tbl.headers[cidx], file_name)
            if input_type == "number":
                if val.strip() == "":
                    val = "0"
                elif not val.strip().lstrip("-").isdigit():
                    return {"ok": False, "error": f"Column '{tbl.headers[cidx]}' requires an integer value"}
            target_row[cidx] = val

        written = _sync_write_ncr(rel, tbl.to_text(), self.server_dir, self.client_dir, self.patch_dir)
        self.items.ensure_loaded(force=True)
        detail = self.get_item(unique, file_name=file_name)
        return {
            "ok": True,
            "unique": unique,
            "file": file_name,
            "written_paths": written,
            "item": detail.get("item"),
        }
