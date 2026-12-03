"""HTTP+JSON Bearer-authenticated client for GameServer's AdminControlServer (127.0.0.1:9095)."""

from __future__ import annotations

from http.client import HTTPConnection
import json
import threading
import time
from typing import Any, Callable

from .log_aggregator import LogAggregator


class AdminApiClient:
    """Drop-in replacement for MasterProtocolClient using authenticated loopback HTTP+JSON."""

    def __init__(
        self,
        host: str,
        port: int,
        token_getter: Callable[[], str],
        logs: LogAggregator,
        world_id: int = 1,
        poll_interval: float = 1.5,
    ) -> None:
        self._host = host
        self._port = int(port)
        self._token_getter = token_getter
        self._logs = logs
        self._world_id = int(world_id)
        self._poll_interval = float(poll_interval)
        self._stop = threading.Event()
        self._lock = threading.Lock()
        self._connected = False
        self._last_update = 0.0
        self._last_health: dict[str, Any] | None = None
        self._thread = threading.Thread(target=self._poll_loop, name="unified-admin-poll", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()

    def _headers(self, extra: dict[str, str] | None = None) -> dict[str, str]:
        hdrs = {
            "Authorization": f"Bearer {self._token_getter() or ''}",
        }
        if extra:
            hdrs.update(extra)
        return hdrs

    def _request(self, method: str, path: str, body: dict[str, Any] | None = None, timeout: float = 4.0) -> tuple[int, dict[str, Any]]:
        conn = HTTPConnection(self._host, self._port, timeout=timeout)
        try:
            payload = b""
            headers = self._headers()
            if body is not None:
                payload = json.dumps(body).encode("utf-8")
                headers["Content-Type"] = "application/json; charset=utf-8"
            conn.request(method, path, body=payload if body is not None else None, headers=headers)
            resp = conn.getresponse()
            raw = resp.read().decode("utf-8", errors="replace")
            try:
                data = json.loads(raw) if raw else {}
            except Exception:
                data = {"ok": False, "raw": raw}
            return resp.status, data if isinstance(data, dict) else {}
        finally:
            conn.close()

    def _poll_loop(self) -> None:
        was_connected = False
        while not self._stop.is_set():
            try:
                status, data = self._request("GET", "/v1/health", timeout=2.0)
                if status == 200 and data.get("ok"):
                    with self._lock:
                        self._connected = True
                        self._last_update = time.time()
                        self._last_health = data
                    if not was_connected:
                        self._logs.append(
                            "Manager",
                            f"Connected to Unified Admin API (http://{self._host}:{self._port})",
                            source="manager",
                        )
                        was_connected = True
                else:
                    with self._lock:
                        self._connected = False
                    if status == 401 and was_connected:
                        self._logs.append("Manager", "Unified Admin API returned 401 Unauthorized (token mismatch)", source="manager", level="WARN")
                    was_connected = False
            except Exception:
                with self._lock:
                    self._connected = False
                if was_connected:
                    self._logs.append("Manager", "Unified Admin API connection closed", source="manager", level="WARN")
                    was_connected = False
            self._stop.wait(self._poll_interval)

    def get_snapshot(self) -> dict[str, Any]:
        with self._lock:
            h = dict(self._last_health) if self._last_health else None
            connected = self._connected
            last_update = self._last_update

        refresh = None
        if h is not None:
            refresh = {
                "max_user_num": int(h.get("max_user_num", 0) or 0),
                "worlds": [
                    {
                        "world_id": int(h.get("world_id", self._world_id) or self._world_id),
                        "fps": int(h.get("fps", 0) or 0),
                        "user_num": int(h.get("user_num", 0) or 0),
                        "max_user_num": int(h.get("max_user_num", 0) or 0),
                        "npc_num": int(h.get("npc_num", 0) or 0),
                        "db_latency": int(h.get("db_latency", 0) or 0),
                        "frame": int(h.get("frame", 0) or 0),
                        "front_connected": bool(h.get("front_gateway_ok", True)),
                        "auth_connected": bool(h.get("auth_db_ok", False)),
                        "db_connected": bool(h.get("game_db_ok", False)),
                        "front_sessions": int(h.get("front_sessions", 0) or 0),
                        "pending_auth_tickets": int(h.get("pending_auth_tickets", 0) or 0),
                    }
                ],
            }
        return {
            "mode": "unified_http",
            "connected": connected,
            "last_update": last_update,
            "refresh": refresh,
        }

    def send_gm_order(self, order: str, world_id: int | None = None) -> tuple[bool, str]:
        _ = world_id
        cmd = (order or "").strip()
        if not cmd:
            return False, "GM command cannot be empty"
        try:
            status, data = self._request("POST", "/v1/gm-order", body={"order": cmd}, timeout=5.0)
            if status == 200 and data.get("ok"):
                # "ok" only means the simulation thread ran the order; "result" is the real outcome.
                # The server returns FALSE for unknown orders and for insufficient GM level, so
                # reporting success on "ok" alone claimed commands had executed when they had not.
                if data.get("result") is True:
                    self._logs.append("Manager", f"Sent GM order (HTTP): {cmd}", source="manager")
                    return True, f"Executed GM command: {cmd}"
                return False, f"Server rejected '{cmd}' (unknown order or GM level too low)"
            err = data.get("error") or f"HTTP {status}"
            return False, f"Unified Admin API rejected '{cmd}': {err}"
        except Exception as exc:
            return False, f"Unified Admin API unavailable on {self._host}:{self._port}: {exc}"

    def reload_config(self) -> tuple[bool, str]:
        try:
            status, data = self._request("POST", "/v1/reload-config", body={}, timeout=4.0)
            if status == 200 and data.get("ok"):
                return True, str(data.get("message") or "UnifiedServer.json reloaded")
            return False, str(data.get("error") or f"HTTP {status}")
        except Exception as exc:
            return False, f"Unified Admin API unavailable: {exc}"

    def request_shutdown(self) -> tuple[bool, str]:
        try:
            status, data = self._request("POST", "/v1/shutdown", body={}, timeout=4.0)
            if status == 200 and data.get("ok"):
                return True, str(data.get("message") or "Shutdown signaled")
            return False, str(data.get("error") or f"HTTP {status}")
        except Exception as exc:
            return False, f"Unified Admin API unavailable: {exc}"
