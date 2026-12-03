"""3x/day event scheduler and manual trigger manager for Luminary V2."""

from __future__ import annotations

import copy
from datetime import datetime, timedelta
import json
from pathlib import Path
import re
import threading
import time
from typing import Any

from .config import read_live_telemetry
from .log_aggregator import LogAggregator
from .master_client import MasterProtocolClient


EVENT_SCHEDULE_PATH = Path(__file__).resolve().parent / "event_schedule.json"
_TIME_RE = re.compile(r"^(?:[01]\d|2[0-3]):[0-5]\d$")

EVENT_META: dict[str, dict[str, Any]] = {
    "dark_army": {
        "label": "Dark Army",
        "has_pct": False,
        "min_pct": 100,
        "max_pct": 100,
    },
    "hunt_exp": {
        "label": "Bonus Hunting EXP",
        "has_pct": True,
        "min_pct": 110,
        "max_pct": 400,
    },
    "manu_exp": {
        "label": "Bonus Manufacture EXP",
        "has_pct": True,
        "min_pct": 110,
        "max_pct": 300,
    },
    "giant_raccoon": {
        "label": "Giant Raccoon",
        "has_pct": False,
        "min_pct": 100,
        "max_pct": 100,
    },
}

DEFAULT_EVENT_SCHEDULE: dict[str, dict[str, Any]] = {
    "dark_army": {
        "enabled": True,
        "times": ["12:00", "18:00", "22:00"],
        "duration_min": 30,
    },
    "hunt_exp": {
        "enabled": True,
        "times": ["13:00", "19:00", "23:00"],
        "duration_min": 60,
        "bonus_pct": 200,
    },
    "manu_exp": {
        "enabled": True,
        "times": ["14:00", "20:00", "00:00"],
        "duration_min": 60,
        "bonus_pct": 200,
    },
    "giant_raccoon": {
        "enabled": True,
        "times": ["12:00", "18:00", "22:00"],
        "duration_min": 30,
    },
}


GIANT_RACCOON_SCHEDULE_PATH = Path(__file__).resolve().parents[2] / "runtime" / "GameServer" / "ServerData" / "GiantRaccoon" / "GiantRaccoonSchedule.txt"
GIANT_RACCOON_DROP_PATH = GIANT_RACCOON_SCHEDULE_PATH.with_name("GiantRaccoonDrop.txt")
BLACK_ARMY_DROP_PATH = (Path(__file__).resolve().parents[2] / "runtime" / "GameServer"
                        / "ServerData" / "BlackArmy" / "BlackArmyDrop.txt")

# Giant Raccoon rolls per hit (out of 10000); Dark Army rolls once per player
# at the end of the war (out of 100).
DROP_TABLES: dict[str, dict[str, Any]] = {
    "black_army": {"label": "Dark Army", "path": BLACK_ARMY_DROP_PATH, "max_total": 100},
    "giant_raccoon": {"label": "Giant Raccoon", "path": GIANT_RACCOON_DROP_PATH, "max_total": 10000},
}

# Spawn points the schedule writes. Real maps are 24..800 per axis; these sit in
# the main field near the town fields.
GIANT_RACCOON_SPAWNS: tuple[tuple[int, int], ...] = ((100, 150), (200, 200), (150, 120))


def _read_giant_raccoon_slots() -> list[tuple[str, int, int, int]]:
    """Returns the parsed (HH:MM, x, y, duration) slots currently in the file."""
    if not GIANT_RACCOON_SCHEDULE_PATH.is_file():
        return []
    slots: list[tuple[str, int, int, int]] = []
    for raw in GIANT_RACCOON_SCHEDULE_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        if len(parts) < 4:
            continue
        try:
            hh, mm, x, y = (int(v) for v in parts[:4])
        except ValueError:
            continue
        if not (0 <= hh <= 23 and 0 <= mm <= 59):
            continue
        dur = 0
        if len(parts) >= 5:
            try:
                dur = int(parts[4])
            except ValueError:
                dur = 0
        slots.append((f"{hh:02d}:{mm:02d}", x, y, dur))
    return slots


def giant_raccoon_is_active(now: datetime | None = None) -> bool:
    """True when the schedule has a slot for the current HH:MM."""
    cur = now or datetime.now()
    hhmm = cur.strftime("%H:%M")
    return any(slot[0] == hhmm for slot in _read_giant_raccoon_slots())


def write_giant_raccoon_window(duration_min: int, logs: Any = None) -> tuple[bool, str]:
    """Writes the schedule with a slot starting now and the next two spread out.

    The server reads the file every tick and starts the event when the wall clock
    matches a slot's hour and minute, so a "now" slot starts it on the next tick.
    """
    now = datetime.now()
    times = [now]
    for step in (6, 12):
        times.append((now + timedelta(hours=step)).replace(minute=now.minute))
    lines = [
        "# Giant Raccoon spawn schedule",
        "# <hour> <minute> <x> <y> [duration_minutes]",
        "# Written by the Server Manager; the server re-reads it every tick.",
    ]
    for idx, slot_time in enumerate(times):
        x, y = GIANT_RACCOON_SPAWNS[idx % len(GIANT_RACCOON_SPAWNS)]
        lines.append(
            f"{slot_time.hour:02d} {slot_time.minute:02d} {x} {y} {max(5, min(360, duration_min))}"
        )
    try:
        GIANT_RACCOON_SCHEDULE_PATH.parent.mkdir(parents=True, exist_ok=True)
        GIANT_RACCOON_SCHEDULE_PATH.write_text("\n".join(lines) + "\n", encoding="ascii")
    except OSError as exc:
        return False, f"Cannot write GiantRaccoonSchedule.txt: {exc}"
    return True, f"wrote {len(times)} slots to GiantRaccoonSchedule.txt"


def clear_giant_raccoon_window() -> tuple[bool, str]:
    """Removes every slot so the event cannot start from the schedule."""
    try:
        if GIANT_RACCOON_SCHEDULE_PATH.is_file():
            GIANT_RACCOON_SCHEDULE_PATH.unlink()
    except OSError as exc:
        return False, f"Cannot clear GiantRaccoonSchedule.txt: {exc}"
    return True, "cleared GiantRaccoonSchedule.txt"


def _read_drop(key: str) -> dict[str, Any]:
    spec = DROP_TABLES[key]
    rows: list[dict[str, Any]] = []
    path = spec["path"]
    if path.is_file():
        for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split()
            if len(parts) < 2:
                continue
            try:
                item, chance = int(parts[0]), int(parts[1])
            except ValueError:
                continue
            lo = int(parts[2]) if len(parts) > 2 and parts[2].lstrip("-").isdigit() else 1
            hi = int(parts[3]) if len(parts) > 3 and parts[3].lstrip("-").isdigit() else lo
            rows.append({"item_unique": item, "chance": chance, "min": max(1, lo), "max": max(lo, hi)})
    return {
        "rows": rows,
        "total_chance": sum(r["chance"] for r in rows),
        "max_total": spec["max_total"],
        "path": str(path),
    }


def _write_drop(key: str, rows: list[dict[str, Any]]) -> tuple[bool, str]:
    spec = DROP_TABLES[key]
    max_total = spec["max_total"]
    cleaned: list[str] = []
    total = 0
    for row in rows:
        try:
            item = int(row.get("item_unique") or 0)
            chance = int(row.get("chance") or 0)
            lo = max(1, int(row.get("min") or 1))
            hi = max(lo, int(row.get("max") or lo))
        except (TypeError, ValueError):
            return False, "item_unique, chance, min and max must be integers"
        if item <= 0:
            return False, "item_unique must be > 0"
        if not (0 < chance <= max_total):
            return False, f"chance must be 1..{max_total}"
        total += chance
        if total > max_total:
            return False, f"total chance must not exceed {max_total}"
        cleaned.append(f"{item} {chance} {lo} {hi}")
    lines = [
        f"# {spec['label']} drop table",
        f"# <item_unique> <chance_in_{max_total}> [min] [max]",
    ] + cleaned
    try:
        spec["path"].parent.mkdir(parents=True, exist_ok=True)
        spec["path"].write_text("\n".join(lines) + "\n", encoding="ascii")
    except OSError as exc:
        return False, f"Cannot write {spec['path'].name}: {exc}"
    return True, f"{len(cleaned)} rows saved (total {total}/{max_total})"


def read_drop_tables() -> dict[str, Any]:
    """Both world mob drop tables, Dark Army first."""
    return {key: _read_drop(key) for key in DROP_TABLES}


def save_drop_table(key: str, rows: list[dict[str, Any]]) -> tuple[bool, str]:
    if key not in DROP_TABLES:
        return False, f"Unknown drop table: {key}"
    return _write_drop(key, rows)


def read_giant_raccoon_drop() -> dict[str, Any]:
    return _read_drop("giant_raccoon")


def save_giant_raccoon_drop(rows: list[dict[str, Any]]) -> tuple[bool, str]:
    return _write_drop("giant_raccoon", rows)


def _compute_next_run(times: list[str], now: datetime | None = None) -> str | None:
    if not times:
        return None
    cur = now or datetime.now()
    candidates: list[datetime] = []
    for t in times:
        if not _TIME_RE.match(t):
            continue
        hh, mm = (int(x) for x in t.split(":"))
        dt = cur.replace(hour=hh, minute=mm, second=0, microsecond=0)
        if dt <= cur:
            dt += timedelta(days=1)
        candidates.append(dt)
    if not candidates:
        return None
    nxt = min(candidates)
    return nxt.strftime("%H:%M") if nxt.date() == cur.date() else f"Tomorrow {nxt.strftime('%H:%M')}"


class EventScheduler:
    """Persists 3x/day event schedules and triggers GameServer GMOrders automatically."""

    def __init__(
        self,
        master: MasterProtocolClient,
        logs: LogAggregator,
        schedule_path: Path | None = None,
    ) -> None:
        self._master = master
        self._logs = logs
        self._path = schedule_path or EVENT_SCHEDULE_PATH
        self._lock = threading.Lock()
        self._stop = threading.Event()
        self._schedule = self._load_from_disk()
        self._active_until: dict[str, float | None] = {k: None for k in EVENT_META}
        self._last_fired_key: dict[str, str] = {}
        self._thread = threading.Thread(target=self._loop, name="event-scheduler", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()

    def _load_from_disk(self) -> dict[str, dict[str, Any]]:
        cfg = copy.deepcopy(DEFAULT_EVENT_SCHEDULE)
        if self._path.is_file():
            try:
                raw = json.loads(self._path.read_text(encoding="utf-8"))
                if isinstance(raw, dict):
                    for key, meta in EVENT_META.items():
                        item = raw.get(key)
                        if not isinstance(item, dict):
                            continue
                        cfg[key]["enabled"] = bool(item.get("enabled", cfg[key]["enabled"]))
                        times = item.get("times")
                        if isinstance(times, list) and len(times) == 3 and all(isinstance(t, str) and _TIME_RE.match(t.strip()) for t in times):
                            cfg[key]["times"] = [t.strip() for t in times]
                        dur = int(item.get("duration_min", cfg[key]["duration_min"]))
                        cfg[key]["duration_min"] = max(5, min(360, dur))
                        if meta["has_pct"]:
                            pct = int(item.get("bonus_pct", cfg[key]["bonus_pct"]))
                            cfg[key]["bonus_pct"] = max(meta["min_pct"], min(meta["max_pct"], pct))
            except Exception:
                pass
        else:
            self._save_to_disk(cfg)
        return cfg

    def _save_to_disk(self, cfg: dict[str, dict[str, Any]]) -> None:
        self._path.parent.mkdir(parents=True, exist_ok=True)
        self._path.write_text(json.dumps(cfg, indent=2) + "\n", encoding="utf-8")

    def update_schedule(self, payload: dict[str, Any]) -> tuple[bool, str | dict[str, Any]]:
        with self._lock:
            updated = copy.deepcopy(self._schedule)
            for key, meta in EVENT_META.items():
                if key not in payload:
                    continue
                item = payload[key]
                if not isinstance(item, dict):
                    return False, f"Invalid object for {key}"
                times = item.get("times")
                if not isinstance(times, list) or len(times) != 3:
                    return False, f"{meta['label']} requires exactly 3 HH:MM times"
                cleaned_times: list[str] = []
                for t in times:
                    ts = str(t).strip()
                    if not _TIME_RE.match(ts):
                        return False, f"Invalid time '{ts}' for {meta['label']} (expected HH:MM)"
                    cleaned_times.append(ts)
                try:
                    dur = int(item.get("duration_min", updated[key]["duration_min"]))
                except (TypeError, ValueError):
                    return False, f"Invalid duration for {meta['label']}"
                if not (5 <= dur <= 360):
                    return False, f"Duration for {meta['label']} must be 5-360 minutes"

                updated[key]["enabled"] = bool(item.get("enabled", updated[key]["enabled"]))
                updated[key]["times"] = cleaned_times
                updated[key]["duration_min"] = dur

                if meta["has_pct"]:
                    try:
                        pct = int(item.get("bonus_pct", updated[key]["bonus_pct"]))
                    except (TypeError, ValueError):
                        return False, f"Invalid bonus % for {meta['label']}"
                    if not (meta["min_pct"] <= pct <= meta["max_pct"]):
                        return False, f"Bonus % for {meta['label']} must be {meta['min_pct']}-{meta['max_pct']}"
                    updated[key]["bonus_pct"] = pct

            self._schedule = updated
            self._save_to_disk(updated)

        self._logs.append("EventScheduler", "Saved 3x/day event schedule configuration", source="manager")
        return True, self.get_status(read_live_telemetry())

    def trigger_event(
        self,
        event_key: str,
        duration_min: int | None = None,
        bonus_pct: int | None = None,
        scheduled: bool = False,
    ) -> tuple[bool, str]:
        if event_key not in EVENT_META:
            return False, f"Unknown event: {event_key}"
        meta = EVENT_META[event_key]
        with self._lock:
            cfg = copy.deepcopy(self._schedule[event_key])

        dur = int(duration_min) if duration_min is not None else int(cfg["duration_min"])
        if dur > 0:
            dur = max(5, min(360, dur))
        else:
            dur = 0

        if event_key == "giant_raccoon":
            # The server reads GiantRaccoonSchedule.txt every tick, so this event
            # is started by writing the file rather than by a GM order. Writing the
            # current HH:MM spawns it within the next tick.
            ok, msg = write_giant_raccoon_window(dur, self._logs)
            if not ok:
                return False, msg
            until = (time.time() + dur * 60) if dur > 0 else None
            with self._lock:
                self._active_until[event_key] = until
            prefix = "Scheduled" if scheduled else "Manual"
            self._logs.append("EventScheduler", f"{prefix} start: {meta['label']} ({msg})", source="ipc")
            return True, f"{meta['label']} started ({msg})"

        if event_key == "dark_army":
            cmd = f"/blackwar {dur}" if dur > 0 else "/blackwar"
            notice = "/nt [Event] Dark Army Invasion has begun!"
        elif event_key == "hunt_exp":
            pct = int(bonus_pct if bonus_pct is not None else cfg.get("bonus_pct", 200))
            pct = max(meta["min_pct"], min(meta["max_pct"], pct))
            cmd = f"/sbonus {pct}"
            notice = f"/nt [Event] Hunting EXP Bonus ({pct}%) is now active!"
        else:
            pct = int(bonus_pct if bonus_pct is not None else cfg.get("bonus_pct", 200))
            pct = max(meta["min_pct"], min(meta["max_pct"], pct))
            cmd = f"/smakebonus {pct}"
            notice = f"/nt [Event] Manufacture EXP Bonus ({pct}%) is now active!"

        ok, msg = self._master.send_gm_order(cmd)
        if not ok:
            return False, msg
        self._master.send_gm_order(notice)

        until = (time.time() + dur * 60) if dur > 0 else None
        with self._lock:
            self._active_until[event_key] = until
        prefix = "Scheduled" if scheduled else "Manual"
        self._logs.append("EventScheduler", f"{prefix} start: {meta['label']} ({cmd})", source="ipc")
        return True, f"{meta['label']} started ({cmd})"

    def stop_event(self, event_key: str, reason: str = "Stopped") -> tuple[bool, str]:
        if event_key not in EVENT_META:
            return False, f"Unknown event: {event_key}"
        meta = EVENT_META[event_key]
        if event_key == "giant_raccoon":
            # Clearing the schedule file is what ends it; the server also ends it
            # on its own when the duration runs out or every raccoon is dead.
            ok, msg = clear_giant_raccoon_window()
            with self._lock:
                self._active_until[event_key] = None
            if not ok:
                return False, msg
            self._logs.append("EventScheduler", f"{reason}: {meta['label']} ({msg})", source="ipc")
            return True, f"{meta['label']} stopped ({msg})"

        cmd_map = {
            "dark_army": "/blackwarend",
            "hunt_exp": "/ebonus",
            "manu_exp": "/emakebonus",
        }
        cmd = cmd_map[event_key]
        ok, msg = self._master.send_gm_order(cmd)
        with self._lock:
            self._active_until[event_key] = None
        if not ok:
            return False, msg
        self._master.send_gm_order(f"/nt [Event] {meta['label']} has ended.")
        self._logs.append("EventScheduler", f"{reason}: {meta['label']} ({cmd})", source="ipc")
        return True, f"{meta['label']} stopped ({cmd})"

    def get_status(self, telemetry: dict[str, Any] | None = None) -> dict[str, Any]:
        tel = telemetry or {}
        now = datetime.now()
        now_epoch = time.time()
        with self._lock:
            out: dict[str, Any] = {}
            for key, meta in EVENT_META.items():
                cfg = copy.deepcopy(self._schedule[key])
                until = self._active_until.get(key)
                remaining_sec = max(0, int(until - now_epoch)) if until and until > now_epoch else 0

                if key == "giant_raccoon":
                    live_active = bool(giant_raccoon_is_active())
                elif key == "dark_army":
                    live_active = bool(tel.get("black_war_active", False))
                    live_rem = int(tel.get("black_war_left_sec", 0) or 0)
                    if live_rem > 0:
                        remaining_sec = live_rem
                elif key == "hunt_exp":
                    live_active = bool(tel.get("bonus_exp", False))
                else:
                    live_active = bool(tel.get("bonus_make", False))

                out[key] = {
                    "label": meta["label"],
                    "enabled": cfg["enabled"],
                    "times": cfg["times"],
                    "duration_min": cfg["duration_min"],
                    "bonus_pct": cfg.get("bonus_pct"),
                    "live_active": live_active,
                    "remaining_sec": remaining_sec,
                    "next_run": _compute_next_run(cfg["times"], now) if cfg["enabled"] else "Disabled",
                    "last_fired": self._last_fired_key.get(key),
                }
            return {
                "server_time": now.strftime("%Y-%m-%d %H:%M:%S"),
                "events": out,
            }

    def _loop(self) -> None:
        while not self._stop.wait(10.0):
            try:
                self._tick()
            except Exception as exc:
                self._logs.append("EventScheduler", f"Scheduler tick error: {exc}", source="manager", level="WARN")

    def _tick(self) -> None:
        tel = read_live_telemetry() or {}
        if not tel.get("db_init_complete"):
            return
        if not self._master.get_snapshot().get("connected"):
            return

        now = datetime.now()
        now_epoch = time.time()
        hhmm = now.strftime("%H:%M")
        minute_key = now.strftime("%Y-%m-%d %H:%M")

        to_stop: list[str] = []
        to_start: list[tuple[str, int, int | None]] = []

        with self._lock:
            for key, cfg in self._schedule.items():
                until = self._active_until.get(key)
                if until is not None and now_epoch >= until:
                    self._active_until[key] = None
                    to_stop.append(key)

                if not cfg.get("enabled"):
                    continue
                if hhmm in cfg.get("times", []) and self._last_fired_key.get(key) != minute_key:
                    self._last_fired_key[key] = minute_key
                    to_start.append((key, int(cfg["duration_min"]), cfg.get("bonus_pct")))

        for key in to_stop:
            # Dark Army ends itself when m_dwLeftTimeClock reaches 0, but /blackwarend safely handles early-end if needed
            if key == "dark_army" and not tel.get("black_war_active", False):
                continue
            self.stop_event(key, reason="Scheduled end")

        for key, dur, pct in to_start:
            self.trigger_event(key, duration_min=dur, bonus_pct=pct, scheduled=True)
