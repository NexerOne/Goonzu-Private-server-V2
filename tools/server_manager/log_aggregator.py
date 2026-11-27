"""Unified thread-safe log aggregator across stdout pipes and disk logs."""

from __future__ import annotations

from collections import deque
from dataclasses import dataclass, asdict
from datetime import datetime
import json
from pathlib import Path
import queue
import re
import threading
from typing import Any


_ERROR_RE = re.compile(r"\b(error|failed|exception|fatal|crash|assert|cannot|unable)\b", re.I)
_WARN_RE = re.compile(r"\b(warn|warning|timeout|retry|skip|skipped|deny|denied|disconnect)\b", re.I)


def classify_level(message: str) -> str:
    """Infer log severity from message text."""
    if _ERROR_RE.search(message):
        return "ERROR"
    if _WARN_RE.search(message):
        return "WARN"
    return "INFO"


@dataclass(frozen=True)
class LogEntry:
    id: int
    ts: str
    service: str
    level: str
    source: str
    message: str


class LogAggregator:
    """Thread-safe log ring buffer + file writer + SSE fan-out."""

    def __init__(self, log_dir: Path, runtime_dir: Path, max_entries: int = 4000) -> None:
        self._log_dir = log_dir
        self._runtime_dir = runtime_dir
        self._log_dir.mkdir(parents=True, exist_ok=True)
        self._entries: deque[LogEntry] = deque(maxlen=max_entries)
        self._next_id = 1
        self._lock = threading.Lock()
        self._subscribers: set[queue.Queue[str]] = set()
        self._disk_cursors: dict[Path, int] = {}
        self._stop_event = threading.Event()
        self._tail_thread = threading.Thread(target=self._tail_loop, name="log-tailer", daemon=True)
        self._tail_thread.start()

    def stop(self) -> None:
        self._stop_event.set()

    def append(self, service: str, message: str, source: str = "stdout", level: str | None = None) -> LogEntry | None:
        clean = message.rstrip("\r\n")
        if not clean:
            return None
        lvl = level or classify_level(clean)
        ts = datetime.now().strftime("%H:%M:%S")
        with self._lock:
            entry = LogEntry(
                id=self._next_id,
                ts=ts,
                service=service,
                level=lvl,
                source=source,
                message=clean,
            )
            self._next_id += 1
            self._entries.append(entry)
            payload = f"event: log\ndata: {json.dumps(asdict(entry))}\n\n"
            dead: list[queue.Queue[str]] = []
            for q in self._subscribers:
                try:
                    q.put_nowait(payload)
                except queue.Full:
                    dead.append(q)
            for q in dead:
                self._subscribers.discard(q)

        if source == "stdout":
            self._write_service_file(service, f"[{ts}] [{lvl}] {clean}\n")
        return entry

    def _write_service_file(self, service: str, line: str) -> None:
        path = self._log_dir / f"{service}.log"
        try:
            if path.exists() and path.stat().st_size > 5 * 1024 * 1024:
                rotated = path.with_suffix(".log.1")
                if rotated.exists():
                    rotated.unlink()
                path.rename(rotated)
            with path.open("a", encoding="utf-8", errors="replace") as f:
                f.write(line)
        except OSError:
            pass

    def query(
        self,
        service: str | None = None,
        level: str | None = None,
        q: str | None = None,
        since_id: int = 0,
        limit: int = 300,
    ) -> list[dict[str, Any]]:
        svc_filter = service.strip().lower() if service and service.lower() != "all" else None
        lvl_filter = level.strip().upper() if level and level.upper() != "ALL" else None
        q_filter = q.strip().lower() if q else None
        with self._lock:
            matched: list[dict[str, Any]] = []
            for e in self._entries:
                if e.id <= since_id:
                    continue
                if svc_filter and e.service.lower() != svc_filter:
                    continue
                if lvl_filter and e.level != lvl_filter:
                    continue
                if q_filter and q_filter not in e.message.lower() and q_filter not in e.service.lower():
                    continue
                matched.append(asdict(e))
            return matched[-limit:] if limit > 0 else matched

    def clear(self) -> None:
        with self._lock:
            self._entries.clear()

    def subscribe(self) -> queue.Queue[str]:
        q: queue.Queue[str] = queue.Queue(maxsize=256)
        with self._lock:
            self._subscribers.add(q)
        return q

    def unsubscribe(self, q: queue.Queue[str]) -> None:
        with self._lock:
            self._subscribers.discard(q)

    def _candidate_disk_logs(self) -> list[tuple[str, Path]]:
        files: list[tuple[str, Path]] = [
            ("GameServer", self._runtime_dir / "GameServer" / "Config" / "GameMaster.log"),
            ("MasterServer", self._runtime_dir / "MasterServer" / "adminlogin.log"),
            ("FrontServer", self._runtime_dir / "FrontServer" / "ProcessLog.txt"),
            ("AuthServer", self._runtime_dir / "AuthServer" / "ProcessLog.txt"),
        ]
        err_dir = self._runtime_dir / "GameServer" / "ErrorLog"
        if err_dir.is_dir():
            logs = sorted(err_dir.glob("*.log"), key=lambda p: p.stat().st_mtime, reverse=True)
            if logs:
                files.append(("GameServer", logs[0]))
        return files

    def _tail_loop(self) -> None:
        for _, path in self._candidate_disk_logs():
            if path.exists():
                self._disk_cursors[path] = path.stat().st_size

        while not self._stop_event.wait(1.0):
            for service, path in self._candidate_disk_logs():
                if not path.exists():
                    continue
                try:
                    size = path.stat().st_size
                    cursor = self._disk_cursors.get(path, size)
                    if size < cursor:
                        cursor = 0
                    if size == cursor:
                        continue
                    with path.open("rb") as f:
                        f.seek(cursor)
                        chunk = f.read(size - cursor)
                    self._disk_cursors[path] = size
                    text = chunk.decode("cp949", errors="replace")
                    for line in text.splitlines():
                        self.append(service, line, source=path.name)
                except OSError:
                    pass
