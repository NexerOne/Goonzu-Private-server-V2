"""Native TCP client for MasterServer port 8200 binary sPacketHeader protocol."""

from __future__ import annotations

import socket
import struct
import threading
import time
from typing import Any

from .log_aggregator import LogAggregator


# Packet IDs from src/AdminSystem/MasterServer/MasterMsg.h
MASTERMSG_REQUEST_GMCLOGIN = 100
MASTERMSG_RESPONSE_GMCLOGIN = 101
MASTERMSG_REPORT_SERVERREFRESHINFO = 110
GOONZUMC_REQUEST_GMORDER = 12015
GOONZUMC_RESPONSE_GMORDER = 13005

MAX_WORLDINFO_NUMBER = 40

# Binary structs verified against Win32 MSVC layout:
# - MasterMsg.h is #pragma pack(1) -> sPacketHeader <HBH (5 bytes)
# - ServerInfo.h uses default alignment (align 4):
#     sFrontServerRefreshInfo: usStatus(H) + 2B pad + dwProcessId(I) + 4 x SI32(4i) = 24 bytes
#     sAuthServerRefreshInfo:  usStatus(H) = 2 bytes
#     sAccountDBManagerRefreshInfo: usStatus(H) = 2 bytes
#     sGameServerRefreshInfo:  15 x H (30B) + 2B pad + 3 x I (12B) + 2 x H (4B) = 48 bytes
#     sGameDBManagerRefreshInfo: usStatus(H) = 2 bytes
HEADER_STRUCT = struct.Struct("<HBH")
FRONT_REFRESH_STRUCT = struct.Struct("<H2xIiiii")
GAME_REFRESH_STRUCT = struct.Struct("<15H2x3I2H")
GM_ORDER_STRUCT = struct.Struct("<HBH256si")
GM_LOGIN_STRUCT = struct.Struct("<HBH20s20s")

EXPECTED_REFRESH_TOTAL_SIZE = (
    HEADER_STRUCT.size
    + 4  # siMaxUserNum
    + FRONT_REFRESH_STRUCT.size
    + 2  # sAuthServerRefreshInfo
    + 2  # sAccountDBManagerRefreshInfo
    + 2  # usCount
    + MAX_WORLDINFO_NUMBER * GAME_REFRESH_STRUCT.size
    + MAX_WORLDINFO_NUMBER * 2
)


def parse_refresh_packet(payload: bytes) -> dict[str, Any]:
    """Decode sReport_RefreshServerInfo (without leading 5-byte sPacketHeader or full packet)."""
    body = payload[HEADER_STRUCT.size :] if len(payload) == EXPECTED_REFRESH_TOTAL_SIZE else payload
    offset = 0
    si_max_user = struct.unpack_from("<i", body, offset)[0]
    offset += 4

    f_status, f_pid, f_users, f_auth_conn, f_game_conn, f_ver = FRONT_REFRESH_STRUCT.unpack_from(body, offset)
    offset += FRONT_REFRESH_STRUCT.size

    auth_status = struct.unpack_from("<H", body, offset)[0]
    offset += 2
    accdb_status = struct.unpack_from("<H", body, offset)[0]
    offset += 2
    world_count = struct.unpack_from("<H", body, offset)[0]
    offset += 2

    worlds: list[dict[str, Any]] = []
    game_array_start = offset
    gamedb_array_start = offset + MAX_WORLDINFO_NUMBER * GAME_REFRESH_STRUCT.size

    for i in range(min(world_count, MAX_WORLDINFO_NUMBER)):
        fields = GAME_REFRESH_STRUCT.unpack_from(body, game_array_start + i * GAME_REFRESH_STRUCT.size)
        db_status = struct.unpack_from("<H", body, gamedb_array_start + i * 2)[0]
        worlds.append(
            {
                "world_index": i + 1,
                "game_status": fields[0],
                "user_num": fields[1],
                "max_user_num": fields[7],
                "npc_num": fields[8],
                "db_latency": fields[9],
                "fps": fields[10],
                "front_connected": bool(fields[11]),
                "auth_connected": bool(fields[12]),
                "db_connected": bool(fields[13]),
                "trade_session": fields[14],
                "frame": fields[15],
                "new_chars": fields[16],
                "del_chars": fields[17],
                "global_users": fields[18],
                "nhn_users": fields[19],
                "gamedb_status": db_status,
            }
        )

    return {
        "max_user_num": si_max_user,
        "world_count": world_count,
        "front": {
            "status": f_status,
            "pid": f_pid,
            "user_num": f_users,
            "auth_connected": bool(f_auth_conn),
            "gameserver_connected": bool(f_game_conn),
            "game_version": f_ver,
        },
        "auth": {"status": auth_status},
        "accountdb": {"status": accdb_status},
        "worlds": worlds,
    }


def encode_gm_order(order: str, world_id: int = 1) -> bytes:
    """Encode GOONZUMC_REQUEST_GMORDER packet matching sRequest_GMC_GMOrder."""
    raw_order = order.encode("cp949", errors="replace")[:255]
    raw_order = raw_order.ljust(256, b"\x00")
    return GM_ORDER_STRUCT.pack(GM_ORDER_STRUCT.size, 0, GOONZUMC_REQUEST_GMORDER, raw_order, int(world_id))


def encode_gmc_login(user_id: str, password: str) -> bytes:
    """Encode MASTERMSG_REQUEST_GMCLOGIN packet matching sRequest_GMCLogin."""
    uid = user_id.encode("ascii", errors="ignore")[:19].ljust(20, b"\x00")
    pw = password.encode("ascii", errors="ignore")[:19].ljust(20, b"\x00")
    return GM_LOGIN_STRUCT.pack(GM_LOGIN_STRUCT.size, 0, MASTERMSG_REQUEST_GMCLOGIN, uid, pw)


class MasterProtocolClient:
    """Maintains persistent TCP connection to MasterServer:8200."""

    def __init__(self, host: str, port: int, logs: LogAggregator, world_id: int = 1) -> None:
        self._host = host
        self._port = port
        self._logs = logs
        self._world_id = world_id
        self._lock = threading.Lock()
        self._sock: socket.socket | None = None
        self._connected = False
        self._last_refresh: dict[str, Any] | None = None
        self._last_refresh_at = 0.0
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._io_loop, name="master-client", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        self._close_socket()

    def _close_socket(self) -> None:
        with self._lock:
            s = self._sock
            self._sock = None
            self._connected = False
        if s is not None:
            try:
                s.close()
            except OSError:
                pass

    def get_snapshot(self) -> dict[str, Any]:
        with self._lock:
            return {
                "connected": self._connected,
                "last_update": self._last_refresh_at,
                "refresh": self._last_refresh,
            }

    def send_gm_order(self, order: str, world_id: int | None = None) -> tuple[bool, str]:
        """Send a slash command (/nt, /block, /unblock, /userkick, /reload ...) via MasterServer."""
        wid = self._world_id if world_id is None else world_id
        pkt = encode_gm_order(order, wid)
        with self._lock:
            s = self._sock
            if s is None or not self._connected:
                return False, "MasterServer TCP client not connected (port 8200)"
            try:
                s.sendall(pkt)
            except OSError as exc:
                self._connected = False
                return False, f"Send failed: {exc}"
        self._logs.append("MasterClient", f"Sent GMOrder (world={wid}): {order}", source="ipc")
        return True, "Dispatched to MasterServer"

    def _io_loop(self) -> None:
        buf = bytearray()
        while not self._stop.is_set():
            if self._sock is None:
                try:
                    s = socket.create_connection((self._host, self._port), timeout=2.0)
                    s.settimeout(1.0)
                    with self._lock:
                        self._sock = s
                        self._connected = True
                    buf.clear()
                    self._logs.append("MasterClient", f"Connected to MasterServer {self._host}:{self._port}", source="ipc")
                except OSError:
                    self._stop.wait(2.5)
                    continue

            try:
                chunk = self._sock.recv(8192)
                if not chunk:
                    raise ConnectionResetError("MasterServer closed connection")
                buf.extend(chunk)
                self._drain_packets(buf)
            except socket.timeout:
                continue
            except OSError:
                self._close_socket()
                self._stop.wait(2.0)

    def _drain_packets(self, buf: bytearray) -> None:
        while len(buf) >= HEADER_STRUCT.size:
            size, _chk, cmd = HEADER_STRUCT.unpack_from(buf, 0)
            if size < HEADER_STRUCT.size or size > 65535:
                buf.clear()
                return
            if len(buf) < size:
                return
            packet = bytes(buf[:size])
            del buf[:size]
            self._handle_packet(cmd, packet)

    def _handle_packet(self, cmd: int, packet: bytes) -> None:
        if cmd == MASTERMSG_REPORT_SERVERREFRESHINFO:
            try:
                parsed = parse_refresh_packet(packet)
                with self._lock:
                    self._last_refresh = parsed
                    self._last_refresh_at = time.time()
            except Exception as exc:
                self._logs.append("MasterClient", f"Refresh parse error: {exc}", source="ipc", level="WARN")
        elif cmd == GOONZUMC_RESPONSE_GMORDER:
            self._logs.append("MasterClient", "Received GMOrder ACK from MasterServer", source="ipc")
