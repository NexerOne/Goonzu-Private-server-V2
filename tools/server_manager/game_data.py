"""NCR file codec, English item catalog loader, and NPCSellList shop editor."""

from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
import random
import shutil
import struct
import threading
from typing import Any

from .config import REPO_ROOT, RUNTIME_DIR

NCR_HEADER_STRUCT = struct.Struct("<4sHHIBB10s")  # 24 bytes: NCryptHeader
MAX_SHOP_ITEMS = 20

VENDOR_CATALOG: list[dict[str, Any]] = [
    {"kind": "KIND_WAITINGWOMAN", "name": "Angelet", "role": "General Supply Vendor (Town Market)"},
    {"kind": "KIND_INVESTMENT", "name": "Clara", "role": "Investment & Special Goods Vendor"},
    {"kind": "KIND_MAGICALRACCOON_NPC", "name": "Magical Raccoon", "role": "Magical Raccoon Event Shop"},
    {"kind": "KIND_GIFTRACCOON", "name": "Gift Raccoon", "role": "Valentine Gift Raccoon Shop"},
    {"kind": "KIND_ANNIVERSARY", "name": "Anniversary NPC", "role": "Anniversary Ring Vendor"},
    {"kind": "KIND_SNACKBAR1", "name": "Snack Bar 1", "role": "Festival Food Stall 1"},
    {"kind": "KIND_SNACKBAR2", "name": "Snack Bar 2", "role": "Festival Food Stall 2"},
    {"kind": "KIND_SNACKBAR3", "name": "Snack Bar 3", "role": "Festival Food Stall 3"},
    {"kind": "KIND_SNACKBAR4", "name": "Snack Bar 4", "role": "Festival Food Stall 4"},
    {"kind": "KIND_CHOCOLATE", "name": "Chocolate Shop", "role": "Valentine Chocolate Vendor"},
]
VENDOR_KINDS: set[str] = {v["kind"] for v in VENDOR_CATALOG}

RARITY_CATEGORIES: set[str] = {
    "sword",
    "spear",
    "staff",
    "axe",
    "bow",
    "gun",
    "helmet",
    "armour",
    "belt",
    "shoes",
    "mantle",
    "ring",
    "neck",
    "hat",
    "dress",
    "avatardress",
    "avatarhat",
    "avatarmantle",
    "avatarneck",
    "avatarring",
    "iron",
    "dish",
    "paper",
    "fishingrod",
}

WEAPON_ELEMENT_CATEGORIES: set[str] = {
    "sword",
    "spear",
    "axe",
    "bow",
    "gun",
    "staff",
    "cannon",
    "torpedo",
}

ARMOR_ELEMENT_CATEGORIES: set[str] = {
    "helmet",
    "armour",
    "belt",
    "shoes",
    "dress",
    "hat",
    "mantle",
    "ring",
    "avatardress",
    "avatarhat",
    "avatarmantle",
    "avatarneck",
    "avatarring",
}

# ItemTypeSoulGuardE.txt is deliberately NOT excluded: it holds the guardian
# (SoulGuard) summon items, which the collection list and the summon flow need.
EXCLUDED_ITEM_FILES: set[str] = {
    "ItemTypeItemBoxE.txt",
}


def ncr_decrypt(raw: bytes) -> bytes:
    """Decrypt Luminary NCR-wrapped payload into plaintext bytes."""
    if len(raw) >= NCR_HEADER_STRUCT.size and raw[:3] == b"NCR":
        _ident, _ver, _enc, data_size, key, _chk, _res = NCR_HEADER_STRUCT.unpack_from(raw, 0)
        end = min(len(raw), NCR_HEADER_STRUCT.size + data_size)
        src = raw[NCR_HEADER_STRUCT.size : end]
        n = len(src)
        if n == 0:
            return b""
        out = bytearray(n)
        for i in range(n - 1):
            out[i] = ((src[i] - key) & 0xFF) ^ src[i + 1]
        out[n - 1] = src[n - 1] ^ key
        return bytes(out)
    return raw


def ncr_encrypt(plain: bytes, key: int | None = None) -> bytes:
    """Encrypt plaintext bytes using Luminary NByteEncrypt + 24-byte NCryptHeader."""
    if key is None:
        key = ord("A") + random.randint(0, ord("Z") - ord("A") - 1)
    size = len(plain)
    enc = bytearray(size)
    if size > 0:
        enc[size - 1] = plain[size - 1] ^ key
        for i in range(size - 2, -1, -1):
            enc[i] = ((plain[i] ^ enc[i + 1]) + key) & 0xFF
    header = NCR_HEADER_STRUCT.pack(b"NCR\x00", 1, 1, size, key & 0xFF, 0, b"\x00" * 10)
    return header + bytes(enc)


def decode_luminary_text(raw: bytes) -> str:
    """Decode NCR-encrypted or plaintext UTF-16LE/CP949 data table text."""
    plain = ncr_decrypt(raw)
    if plain.startswith(b"\xff\xfe"):
        return plain[2:].decode("utf-16le", errors="replace")
    if len(plain) >= 2 and plain[1:2] == b"\x00":
        return plain.decode("utf-16le", errors="replace")
    return plain.decode("cp949", errors="replace")


def encode_luminary_ncr_text(text: str, key: int | None = None) -> bytes:
    """Encode text as UTF-16LE with BOM wrapped in Luminary NCR format."""
    norm = text.replace("\r\n", "\n").replace("\r", "\n").replace("\n", "\r\n")
    payload = b"\xff\xfe" + norm.encode("utf-16le")
    return ncr_encrypt(payload, key=key)


@dataclass(frozen=True)
class GameItem:
    unique: int
    name: str
    category: str
    supports_rarity: bool = False
    default_warranty_days: int = 0
    element_slot: str = "none"


def _item_to_dict(it: GameItem) -> dict[str, Any]:
    return {
        "unique": it.unique,
        "name": it.name,
        "category": it.category,
        "supports_rarity": it.supports_rarity,
        "default_warranty_days": it.default_warranty_days,
        "element_slot": it.element_slot,
    }


def _load_item_text_mgr(item_dir: Path) -> dict[int, str]:
    """Load official English item names from TextMgr_Item_ENG.ntx."""
    candidates = [
        RUNTIME_DIR / "GameServer" / "TextMgr" / "TextMgr_Item_ENG.ntx",
        item_dir.parent.parent / "TextMgr" / "TextMgr_Item_ENG.ntx",
        REPO_ROOT.parent / "Luminary_Client" / "TextMgr" / "TextMgr_Item_ENG.ntx",
    ]
    names: dict[int, str] = {}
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
                    names[int(parts[0].strip())] = val
        if names:
            return names
    return names


class ItemCatalog:
    """Cached searchable catalog loaded from Luminary Item/Data/ItemType*E.txt."""

    def __init__(self, item_data_dirs: list[Path] | None = None) -> None:
        self._lock = threading.Lock()
        self._dirs = item_data_dirs or [
            RUNTIME_DIR / "GameServer" / "Item" / "Data",
            REPO_ROOT.parent / "Luminary_Client" / "Item" / "Data",
        ]
        self._by_unique: dict[int, GameItem] = {}
        self._items: list[GameItem] = []
        self._loaded_dir: Path | None = None

    def _find_item_dir(self) -> Path | None:
        for d in self._dirs:
            if d.is_dir() and any(d.glob("ItemType*E.txt")):
                return d
        return None

    def ensure_loaded(self, force: bool = False) -> None:
        with self._lock:
            if self._items and not force:
                return
            item_dir = self._find_item_dir()
            if item_dir is None:
                return
            ntx_names = _load_item_text_mgr(item_dir)
            by_unique: dict[int, GameItem] = {}
            for path in sorted(item_dir.glob("ItemType*E.txt")):
                if path.name in EXCLUDED_ITEM_FILES:
                    continue
                stem = path.stem
                cat = stem[len("ItemType") :]
                if cat.endswith("E"):
                    cat = cat[:-1]
                try:
                    txt = decode_luminary_text(path.read_bytes())
                except Exception:
                    continue
                lines = txt.splitlines()
                data_idx = next((i for i, l in enumerate(lines) if l.strip().lower() == "<data>"), -1)
                if data_idx < 0 or data_idx + 1 >= len(lines):
                    continue
                headers = [h.strip().lower() for h in lines[data_idx + 1].split("\t")]
                uid_col = 0
                name_col = 1
                if "unique" in headers:
                    uid_col = headers.index("unique")
                for cname in ("namee", "name"):
                    if cname in headers:
                        name_col = headers.index(cname)
                        break
                usedate_col = next((i for i, h in enumerate(headers) if h in ("usedate", "dateuseday", "use_date")), -1)
                cat_l = (cat or "").lower()
                supports_rarity = cat_l in RARITY_CATEGORIES
                if cat_l in WEAPON_ELEMENT_CATEGORIES:
                    element_slot = "weapon"
                elif cat_l in ARMOR_ELEMENT_CATEGORIES:
                    element_slot = "armor"
                else:
                    element_slot = "none"

                for row in lines[data_idx + 2 :]:
                    stripped = row.strip()
                    if not stripped:
                        continue
                    if stripped.lower() == "<end>":
                        break
                    if stripped.startswith("//"):
                        continue
                    cols = row.split("\t")
                    if len(cols) <= max(uid_col, name_col):
                        continue
                    try:
                        uid = int(cols[uid_col].strip())
                    except ValueError:
                        continue
                    if uid <= 0:
                        continue
                    name = ntx_names.get(uid) or cols[name_col].strip() or f"Item #{uid}"
                    warranty_days = 0
                    if usedate_col >= 0 and len(cols) > usedate_col:
                        ud_s = cols[usedate_col].strip()
                        if ud_s.isdigit():
                            warranty_days = max(0, int(ud_s))
                    by_unique.setdefault(
                        uid,
                        GameItem(
                            unique=uid,
                            name=name,
                            category=cat or "Misc",
                            supports_rarity=supports_rarity,
                            default_warranty_days=warranty_days,
                            element_slot=element_slot,
                        ),
                    )

            self._by_unique = by_unique
            self._items = sorted(by_unique.values(), key=lambda x: x.unique)
            self._loaded_dir = item_dir

    def get_name(self, item_unique: int) -> str:
        self.ensure_loaded()
        item = self._by_unique.get(int(item_unique))
        return item.name if item else f"Unknown Item #{item_unique}"

    def get_item(self, item_unique: int) -> dict[str, Any] | None:
        self.ensure_loaded()
        item = self._by_unique.get(int(item_unique))
        if item is None:
            return None
        return _item_to_dict(item)

    def search(self, query: str = "", limit: int = 80, offset: int = 0) -> list[dict[str, Any]]:
        self.ensure_loaded()
        cap = max(1, min(int(limit), 200))
        skip = max(0, int(offset))
        q = query.strip().lower()
        if not q:
            return [_item_to_dict(it) for it in self._items[skip:skip + cap]]

        tokens = [t for t in q.split() if t]
        exact: list[GameItem] = []
        prefix: list[GameItem] = []
        other: list[GameItem] = []
        q_int = int(q) if q.isdigit() else None

        for it in self._items:
            uid_s = str(it.unique)
            name_l = it.name.lower()
            cat_l = it.category.lower()
            hay = f"{uid_s} {name_l} {cat_l}"
            if not all(tok in hay for tok in tokens):
                continue
            if (q_int is not None and it.unique == q_int) or name_l == q:
                exact.append(it)
            elif name_l.startswith(q) or uid_s.startswith(q):
                prefix.append(it)
            else:
                other.append(it)

        ranked = exact + prefix + other
        return [_item_to_dict(it) for it in ranked[skip:skip + cap]]


class NpcShopManager:
    """Reads and writes Luminary Data/NPCSellList.txt safely with client sync."""

    def __init__(
        self,
        catalog: ItemCatalog,
        server_sell_path: Path | None = None,
        client_sell_path: Path | None = None,
    ) -> None:
        self._lock = threading.Lock()
        self.catalog = catalog
        self.server_sell_path = server_sell_path or (RUNTIME_DIR / "GameServer" / "Data" / "NPCSellList.txt")
        self.client_sell_path = client_sell_path or (REPO_ROOT.parent / "Luminary_Client" / "Data" / "NPCSellList.txt")

    def _read_rows(self) -> list[tuple[str, int, int]]:
        if not self.server_sell_path.is_file():
            raise FileNotFoundError(f"NPCSellList.txt not found at {self.server_sell_path}")
        txt = decode_luminary_text(self.server_sell_path.read_bytes())
        lines = txt.splitlines()
        data_idx = next((i for i, l in enumerate(lines) if l.strip().lower().startswith("<data>")), -1)
        if data_idx < 0:
            raise ValueError("Invalid NPCSellList.txt format: missing <Data>")
        rows: list[tuple[str, int, int]] = []
        for row in lines[data_idx + 2 :]:
            stripped = row.strip()
            if not stripped:
                continue
            if stripped.lower().startswith("<end>"):
                break
            if stripped.startswith("//"):
                continue
            cols = [c.strip() for c in row.split("\t") if c.strip() != ""]
            if len(cols) < 3:
                cols = row.split()
            if len(cols) < 3:
                continue
            kind = cols[0]
            try:
                uid = int(cols[1])
                price = int(cols[2])
            except ValueError:
                continue
            rows.append((kind, uid, price))
        return rows

    def get_shops(self) -> dict[str, Any]:
        self.catalog.ensure_loaded()
        with self._lock:
            rows = self._read_rows()

        grouped: dict[str, list[dict[str, Any]]] = {v["kind"]: [] for v in VENDOR_CATALOG}
        extra_counts: dict[str, int] = {}
        for kind, uid, price in rows:
            if kind in grouped:
                info = self.catalog.get_item(uid)
                grouped[kind].append(
                    {
                        "item_unique": uid,
                        "item_name": info["name"] if info else f"Item #{uid}",
                        "category": info["category"] if info else "Unknown",
                        "price": price,
                    }
                )
            else:
                extra_counts[kind] = extra_counts.get(kind, 0) + 1

        vendors = []
        for v in VENDOR_CATALOG:
            items = grouped.get(v["kind"], [])
            vendors.append(
                {
                    **v,
                    "item_count": len(items),
                    "max_items": MAX_SHOP_ITEMS,
                    "items": items,
                }
            )
        return {
            "ok": True,
            "max_items": MAX_SHOP_ITEMS,
            "sell_list_path": str(self.server_sell_path),
            "vendors": vendors,
            "extra_kinds": extra_counts,
            "notes": [
                "Reco (KIND_RUSSIATRADER) opens the Global Trade Server window rather than an NPCSellList.txt vendor shop.",
                "Shops load live from GameServer on /reload npcitem (no client restart required).",
            ],
        }

    def update_shop(self, npc_kind: str, items: list[dict[str, Any]]) -> dict[str, Any]:
        kind = npc_kind.strip()
        if kind not in VENDOR_KINDS:
            raise ValueError(f"Unsupported editable NPC vendor: {kind}")
        if not isinstance(items, list):
            raise ValueError("items must be a list")
        if len(items) > MAX_SHOP_ITEMS:
            raise ValueError(f"A vendor shop can hold at most {MAX_SHOP_ITEMS} items")

        cleaned: list[tuple[str, int, int]] = []
        seen_uniques: set[int] = set()
        for entry in items:
            if not isinstance(entry, dict):
                raise ValueError("Each shop item entry must be an object")
            try:
                uid = int(entry.get("item_unique"))
                price = int(entry.get("price"))
            except (TypeError, ValueError) as exc:
                raise ValueError("Item unique ID and price must be integers") from exc
            if uid <= 0:
                raise ValueError(f"Invalid item_unique: {uid}")
            if price < 1 or price > 2_000_000_000:
                raise ValueError(f"Price for item {uid} must be between 1 and 2,000,000,000")
            if uid in seen_uniques:
                raise ValueError(f"Duplicate item_unique {uid} in {kind}")
            seen_uniques.add(uid)
            cleaned.append((kind, uid, price))

        with self._lock:
            existing = self._read_rows()
            # Keep unknown/extra rows while rewriting known vendors in canonical order.
            by_kind: dict[str, list[tuple[str, int, int]]] = {v["kind"]: [] for v in VENDOR_CATALOG}
            extra_rows: list[tuple[str, int, int]] = []
            for r_kind, r_uid, r_price in existing:
                if r_kind == kind:
                    continue
                if r_kind in by_kind:
                    by_kind[r_kind].append((r_kind, r_uid, r_price))
                else:
                    extra_rows.append((r_kind, r_uid, r_price))
            by_kind[kind] = cleaned

            ordered_rows: list[tuple[str, int, int]] = []
            for v in VENDOR_CATALOG:
                ordered_rows.extend(by_kind[v["kind"]])
            ordered_rows.extend(extra_rows)

            today = datetime.now().strftime("%Y-%m-%d")
            lines = [
                "NPCSellList\t\t",
                f"{today}\t\t",
                "ServerManager\t\t",
                "<Data>\t\t",
                "NPCKind\tItemUnique\tPrice",
            ]
            for r_kind, r_uid, r_price in ordered_rows:
                lines.append(f"{r_kind}\t{r_uid}\t{r_price}")
            lines.append("<End>\t\t")
            encrypted = encode_luminary_ncr_text("\r\n".join(lines) + "\r\n")

            # Preserve one-time backup before first write
            bak = self.server_sell_path.with_suffix(".txt.bak")
            if not bak.exists() and self.server_sell_path.exists():
                shutil.copy2(self.server_sell_path, bak)

            tmp = self.server_sell_path.with_suffix(".txt.tmp")
            tmp.write_bytes(encrypted)
            tmp.replace(self.server_sell_path)

            client_synced = False
            if self.client_sell_path and self.client_sell_path.parent.is_dir():
                try:
                    if self.client_sell_path.resolve() != self.server_sell_path.resolve():
                        c_bak = self.client_sell_path.with_suffix(".txt.bak")
                        if not c_bak.exists() and self.client_sell_path.exists():
                            shutil.copy2(self.client_sell_path, c_bak)
                        c_tmp = self.client_sell_path.with_suffix(".txt.tmp")
                        c_tmp.write_bytes(encrypted)
                        c_tmp.replace(self.client_sell_path)
                        client_synced = True
                except OSError:
                    client_synced = False

        return {
            "ok": True,
            "npc_kind": kind,
            "item_count": len(cleaned),
            "client_synced": client_synced,
        }


SKILL_DEFS: tuple[tuple[int, str, str, int, int, str], ...] = (
    # (unique, code, category, text_id, max_base_level, fallback_name)
    (16, "USESWORD1", "Weapon Mastery", 2865, 30, "Sword"),
    (17, "USESPEAR1", "Weapon Mastery", 2866, 30, "Spear"),
    (19, "USEAXE1", "Weapon Mastery", 2867, 30, "Axe"),
    (21, "USESTAFF1", "Weapon Mastery", 2868, 30, "Cane"),
    (18, "USEBOW1", "Weapon Mastery", 2869, 30, "Bow"),
    (20, "USEGUN1", "Weapon Mastery", 2870, 30, "Gun"),
    (5, "MAKESWORD1", "Weapon Crafting", 2854, 30, "Sword Manufacturing Skill"),
    (6, "MAKESPEAR1", "Weapon Crafting", 2855, 30, "Spear Manufacturing Skill"),
    (7, "MAKEAXE1", "Weapon Crafting", 2856, 30, "Axe Manufacturing Skill"),
    (8, "MAKESTAFF1", "Weapon Crafting", 2857, 30, "Cane Manufacturing Skill"),
    (9, "MAKEBOW1", "Weapon Crafting", 2858, 30, "Bow Manufacturing Skill"),
    (10, "MAKEGUN1", "Weapon Crafting", 2859, 30, "Gun Manufacturing Skill"),
    (3, "MAKEARMOUR1", "Armor Crafting", 2852, 30, "Armor Manufacturing Skill"),
    (4, "MAKEHELMET1", "Armor Crafting", 2853, 30, "Helmet Manufacturing Skill"),
    (12, "MAKEBELT1", "Armor Crafting", 2862, 30, "Belt Manufacturing Skill"),
    (11, "MAKESHOES", "Armor Crafting", 2861, 30, "Shoes Manufacturing Skill"),
    (1, "MAKEMED", "Production & Tools", 2851, 30, "Prescription Skill"),
    (2, "MAKEFOOD", "Production & Tools", 2842, 30, "Cooking Skill"),
    (27, "MAKEIRON1", "Production & Tools", 2871, 30, "Ironware Manufacturing Skill"),
    (54, "MAKETOOL1", "Production & Tools", 5774, 30, "Tool manufacturing technique"),
    (23, "FISH", "Gathering", 2881, 20, "Fishing Skill"),
    (34, "FARM", "Gathering", 2883, 30, "Farming Skill"),
    (35, "MINE", "Gathering", 2884, 30, "Mining Skill"),
    (116, "MAKEAVATAR_DRESS", "Clothing Crafting", 10317, 30, "Clothes Manufacturing Skill"),
    (117, "MAKEAVATAR_HAT", "Clothing Crafting", 10318, 30, "Hat Manufacturing Skill"),
    (118, "MAKEAVATAR_MANTLE", "Clothing Crafting", 10319, 30, "Cloak Manufacturing Skill"),
    (119, "MAKEAVATAR_RING", "Accessory Crafting", 10320, 30, "Ring Manufacturing Skill"),
    (120, "MAKEAVATAR_NECK", "Accessory Crafting", 10321, 30, "Necklace Manufacturing Skill"),
    (31, "CAPTURE", "Other Skills", 2877, 30, "Capture Skill"),
    (22, "SUMMON", "Other Skills", 2878, 30, "Summon Skill"),
    (26, "HORSETRAINING1", "Other Skills", 2876, 30, "Horse Training Skill"),
)


def _load_text_mgr_eng() -> dict[int, str]:
    candidates = [
        RUNTIME_DIR / "GameServer" / "TextMgr" / "TextMgr_Text_ENG.ntx",
        REPO_ROOT.parent / "Luminary_Client" / "TextMgr" / "TextMgr_Text_ENG.ntx",
    ]
    names: dict[int, str] = {}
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
                    names[int(parts[0].strip())] = val
        if names:
            return names
    return names


class SkillCatalog:
    """Catalog of all Luminary skills resolved against TextMgr_Text_ENG.ntx."""

    def __init__(self) -> None:
        self._lock = threading.Lock()
        self._skills: list[dict[str, Any]] = []
        self._by_unique: dict[int, dict[str, Any]] = {}

    def ensure_loaded(self, force: bool = False) -> None:
        with self._lock:
            if self._skills and not force:
                return
            tmap = _load_text_mgr_eng()
            skills: list[dict[str, Any]] = []
            by_u: dict[int, dict[str, Any]] = {}
            for uid, code, cat, text_id, max_lvl, fallback in SKILL_DEFS:
                entry = {
                    "unique": uid,
                    "code": code,
                    "category": cat,
                    "text_id": text_id,
                    "max_base_level": max_lvl,
                    "name": tmap.get(text_id, fallback),
                }
                skills.append(entry)
                by_u[uid] = entry
            self._skills = skills
            self._by_unique = by_u

    def list_skills(self) -> list[dict[str, Any]]:
        self.ensure_loaded()
        return list(self._skills)

    def get(self, unique: int) -> dict[str, Any] | None:
        self.ensure_loaded()
        return self._by_unique.get(unique)


class GameDataService:
    """Facade combining searchable ItemCatalog, NpcShopManager, and SkillCatalog."""

    def __init__(self) -> None:
        self.items = ItemCatalog()
        self.shops = NpcShopManager(self.items)
        self.skills = SkillCatalog()
