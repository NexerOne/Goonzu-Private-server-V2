"""Pure Win32 ctypes process telemetry, port inspection, and graceful shutdown."""

from __future__ import annotations

import ctypes
from ctypes import wintypes
import os
import time
from typing import Any


kernel32 = ctypes.windll.kernel32
psapi = ctypes.windll.psapi
iphlpapi = ctypes.windll.iphlpapi
user32 = ctypes.windll.user32

PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
PROCESS_VM_READ = 0x0010
TH32CS_SNAPPROCESS = 0x00000002
EVENT_MODIFY_STATE = 0x0002
SYNCHRONIZE = 0x00100000
WM_CLOSE = 0x0010
SW_HIDE = 0
SW_SHOW = 5
SW_RESTORE = 9

AF_INET = 2
TCP_TABLE_OWNER_PID_LISTENER = 3


class FILETIME(ctypes.Structure):
    _fields_ = [("dwLowDateTime", wintypes.DWORD), ("dwHighDateTime", wintypes.DWORD)]


class PROCESS_MEMORY_COUNTERS(ctypes.Structure):
    _fields_ = [
        ("cb", wintypes.DWORD),
        ("PageFaultCount", wintypes.DWORD),
        ("PeakWorkingSetSize", ctypes.c_size_t),
        ("WorkingSetSize", ctypes.c_size_t),
        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
        ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
        ("PagefileUsage", ctypes.c_size_t),
        ("PeakPagefileUsage", ctypes.c_size_t),
    ]


class PROCESSENTRY32W(ctypes.Structure):
    _fields_ = [
        ("dwSize", wintypes.DWORD),
        ("cntUsage", wintypes.DWORD),
        ("th32ProcessID", wintypes.DWORD),
        ("th32DefaultHeapID", ctypes.POINTER(ctypes.c_ulong)),
        ("th32ModuleID", wintypes.DWORD),
        ("cntThreads", wintypes.DWORD),
        ("th32ParentProcessID", wintypes.DWORD),
        ("pcPriClassBase", wintypes.LONG),
        ("dwFlags", wintypes.DWORD),
        ("szExeFile", wintypes.WCHAR * 260),
    ]


class MIB_TCPROW_OWNER_PID(ctypes.Structure):
    _fields_ = [
        ("dwState", wintypes.DWORD),
        ("dwLocalAddr", wintypes.DWORD),
        ("dwLocalPort", wintypes.DWORD),
        ("dwRemoteAddr", wintypes.DWORD),
        ("dwRemotePort", wintypes.DWORD),
        ("dwOwningPid", wintypes.DWORD),
    ]


def _ft_to_seconds(ft: FILETIME) -> float:
    ticks = (ft.dwHighDateTime << 32) | ft.dwLowDateTime
    return ticks / 10_000_000.0


def _ntohs(val: int) -> int:
    port16 = val & 0xFFFF
    return ((port16 & 0xFF) << 8) | ((port16 >> 8) & 0xFF)


class ProcessSampler:
    """Tracks Win32 CPU% and RAM per PID without spawning external commands."""

    def __init__(self) -> None:
        self._prev_times: dict[int, tuple[float, float]] = {}
        self._cpu_count = max(1, os.cpu_count() or 1)

    def sample(self, pid: int) -> dict[str, Any]:
        """Return alive, cpu_percent, ram_mb, uptime_sec for pid."""
        if not pid or pid <= 0:
            return {"alive": False, "cpu_percent": 0.0, "ram_mb": 0.0, "uptime_sec": 0.0}

        handle = kernel32.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, False, pid)
        if not handle:
            self._prev_times.pop(pid, None)
            return {"alive": False, "cpu_percent": 0.0, "ram_mb": 0.0, "uptime_sec": 0.0}

        try:
            exit_code = wintypes.DWORD(0)
            if not kernel32.GetExitCodeProcess(handle, ctypes.byref(exit_code)) or exit_code.value != 259:
                self._prev_times.pop(pid, None)
                return {"alive": False, "cpu_percent": 0.0, "ram_mb": 0.0, "uptime_sec": 0.0}

            ct, et, kt, ut = FILETIME(), FILETIME(), FILETIME(), FILETIME()
            cpu_pct = 0.0
            uptime_sec = 0.0
            if kernel32.GetProcessTimes(handle, ctypes.byref(ct), ctypes.byref(et), ctypes.byref(kt), ctypes.byref(ut)):
                now_wall = time.monotonic()
                proc_sec = _ft_to_seconds(kt) + _ft_to_seconds(ut)
                prev = self._prev_times.get(pid)
                if prev is not None:
                    prev_proc, prev_wall = prev
                    dt = now_wall - prev_wall
                    if dt > 0.05:
                        cpu_pct = max(0.0, min(100.0, ((proc_sec - prev_proc) / (dt * self._cpu_count)) * 100.0))
                self._prev_times[pid] = (proc_sec, now_wall)

                now_ft = FILETIME()
                kernel32.GetSystemTimeAsFileTime(ctypes.byref(now_ft))
                uptime_sec = max(0.0, _ft_to_seconds(now_ft) - _ft_to_seconds(ct))

            pmc = PROCESS_MEMORY_COUNTERS()
            pmc.cb = ctypes.sizeof(pmc)
            ram_mb = 0.0
            if psapi.GetProcessMemoryInfo(handle, ctypes.byref(pmc), pmc.cb):
                ram_mb = round(pmc.WorkingSetSize / (1024 * 1024), 1)

            return {
                "alive": True,
                "cpu_percent": round(cpu_pct, 1),
                "ram_mb": ram_mb,
                "uptime_sec": int(uptime_sec),
            }
        finally:
            kernel32.CloseHandle(handle)


def get_listening_ports_by_pid() -> dict[int, list[int]]:
    """Query Win32 IPv4 TCP listener table mapped by owning PID."""
    result: dict[int, list[int]] = {}
    size = wintypes.DWORD(0)
    iphlpapi.GetExtendedTcpTable(None, ctypes.byref(size), False, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0)
    if size.value == 0:
        return result

    buf = (ctypes.c_ubyte * size.value)()
    ret = iphlpapi.GetExtendedTcpTable(ctypes.byref(buf), ctypes.byref(size), False, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0)
    if ret != 0:
        return result

    num_entries = ctypes.cast(buf, ctypes.POINTER(wintypes.DWORD)).contents.value
    row_offset = ctypes.sizeof(wintypes.DWORD)
    row_size = ctypes.sizeof(MIB_TCPROW_OWNER_PID)
    base_addr = ctypes.addressof(buf) + row_offset
    for idx in range(num_entries):
        row = MIB_TCPROW_OWNER_PID.from_address(base_addr + idx * row_size)
        port = _ntohs(row.dwLocalPort)
        pid = int(row.dwOwningPid)
        ports = result.setdefault(pid, [])
        if port not in ports:
            ports.append(port)
    for ports in result.values():
        ports.sort()
    return result


def get_process_image_path(pid: int) -> str | None:
    """Return full normalized executable path for pid, or None if inaccessible."""
    handle = kernel32.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not handle:
        return None
    try:
        buf = ctypes.create_unicode_buffer(1024)
        size = wintypes.DWORD(len(buf))
        if kernel32.QueryFullProcessImageNameW(handle, 0, buf, ctypes.byref(size)):
            return os.path.normcase(os.path.abspath(buf.value))
    finally:
        kernel32.CloseHandle(handle)
    return None


def discover_running_executables(target_paths: dict[str, str]) -> dict[str, int]:
    """Find running PIDs whose executable path matches target_paths ({service: norm_path})."""
    wanted = {os.path.normcase(os.path.abspath(p)): name for name, p in target_paths.items()}
    found: dict[str, int] = {}
    snap = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
    if snap == wintypes.HANDLE(-1).value:
        return found
    try:
        entry = PROCESSENTRY32W()
        entry.dwSize = ctypes.sizeof(entry)
        if not kernel32.Process32FirstW(snap, ctypes.byref(entry)):
            return found
        while True:
            pid = int(entry.th32ProcessID)
            if pid > 4:
                img = get_process_image_path(pid)
                if img and img in wanted:
                    svc = wanted[img]
                    found.setdefault(svc, pid)
            if not kernel32.Process32NextW(snap, ctypes.byref(entry)):
                break
    finally:
        kernel32.CloseHandle(snap)
    return found


def find_hwnds_for_pid(pid: int) -> list[int]:
    """Enumerate top-level window handles belonging to pid."""
    hwnds: list[int] = []
    EnumWindowsProc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def callback(hwnd: int, _lparam: int) -> bool:
        win_pid = wintypes.DWORD(0)
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(win_pid))
        if int(win_pid.value) == pid:
            hwnds.append(int(hwnd))
        return True

    user32.EnumWindows(EnumWindowsProc(callback), 0)
    return hwnds


def is_pid_window_visible(pid: int) -> bool:
    """Return True if any window owned by pid is currently visible."""
    return any(bool(user32.IsWindowVisible(hwnd)) for hwnd in find_hwnds_for_pid(pid))


def set_pid_window_visibility(pid: int, visible: bool) -> bool:
    """Show or hide top-level windows belonging to pid."""
    hwnds = find_hwnds_for_pid(pid)
    if not hwnds:
        return False
    cmd = SW_SHOW if visible else SW_HIDE
    for hwnd in hwnds:
        user32.ShowWindow(hwnd, cmd)
        if visible:
            user32.ShowWindow(hwnd, SW_RESTORE)
    return True


def signal_graceful_shutdown(pid: int, is_gui: bool = False) -> bool:
    """Signal graceful shutdown via Local\\GoonZuShutdown_<pid> event and/or WM_CLOSE."""
    signaled = False
    event_name = f"Local\\GoonZuShutdown_{pid}"
    h_evt = kernel32.OpenEventW(EVENT_MODIFY_STATE, False, event_name)
    if h_evt:
        try:
            if kernel32.SetEvent(h_evt):
                signaled = True
        finally:
            kernel32.CloseHandle(h_evt)

    if is_gui:
        for hwnd in find_hwnds_for_pid(pid):
            if user32.PostMessageW(hwnd, WM_CLOSE, 0, 0):
                signaled = True
    return signaled


def wait_for_pid_exit(pid: int, timeout_sec: float) -> bool:
    """Wait up to timeout_sec for pid to terminate cleanly."""
    handle = kernel32.OpenProcess(SYNCHRONIZE, False, pid)
    if not handle:
        return True
    try:
        res = kernel32.WaitForSingleObject(handle, max(0, int(timeout_sec * 1000)))
        return res == 0
    finally:
        kernel32.CloseHandle(handle)
