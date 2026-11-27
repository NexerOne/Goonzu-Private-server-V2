"""Ordered cluster process lifecycle manager with headless piping and graceful countdown restart."""

from __future__ import annotations

import subprocess
import threading
import time
from typing import Any

from .config import SERVICE_BY_NAME, SERVICE_SPECS, ServiceSpec
from .log_aggregator import LogAggregator
from .master_client import MasterProtocolClient
from .win32_proc import (
    ProcessSampler,
    discover_running_executables,
    get_listening_ports_by_pid,
    is_pid_window_visible,
    set_pid_window_visibility,
    signal_graceful_shutdown,
    wait_for_pid_exit,
)


CREATE_NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000)


class ProcessManager:
    """Supervises all 8 Luminary cluster services cleanly."""

    def __init__(self, logs: LogAggregator, master_client: MasterProtocolClient) -> None:
        self._logs = logs
        self._master = master_client
        self._sampler = ProcessSampler()
        self._lock = threading.Lock()
        self._procs: dict[str, subprocess.Popen[bytes]] = {}
        self._pids: dict[str, int] = {}
        self._desired_gui_visible: dict[str, bool] = {"GameServer": False}
        self._cluster_op: dict[str, Any] = {
            "active": False,
            "mode": "",
            "phase": "idle",
            "progress": 0,
            "total": len(SERVICE_SPECS),
            "remaining_sec": 0,
            "message": "",
        }
        self._graceful_cancel = threading.Event()
        self._attach_existing()

    def _attach_existing(self) -> None:
        targets = {s.name: str(s.exe_path) for s in SERVICE_SPECS}
        found = discover_running_executables(targets)
        for name, pid in found.items():
            self._pids[name] = pid
            self._logs.append("Manager", f"Re-attached to running {name} (PID={pid})", source="manager")

    def _refresh_pids(self) -> dict[str, int]:
        targets = {s.name: str(s.exe_path) for s in SERVICE_SPECS}
        discovered = discover_running_executables(targets)
        with self._lock:
            for name in list(self._pids.keys()):
                proc = self._procs.get(name)
                if proc is not None and proc.poll() is not None:
                    self._procs.pop(name, None)
                    self._pids.pop(name, None)
                elif name not in discovered:
                    metrics = self._sampler.sample(self._pids[name])
                    if not metrics["alive"]:
                        self._pids.pop(name, None)
            for name, pid in discovered.items():
                self._pids.setdefault(name, pid)
            return dict(self._pids)

    def get_services_status(self) -> list[dict[str, Any]]:
        pids = self._refresh_pids()
        ports_map = get_listening_ports_by_pid()
        rows: list[dict[str, Any]] = []
        for spec in SERVICE_SPECS:
            pid = pids.get(spec.name)
            metrics = self._sampler.sample(pid) if pid else {"alive": False, "cpu_percent": 0.0, "ram_mb": 0.0, "uptime_sec": 0}
            alive = bool(metrics["alive"])
            if not alive:
                pid = None
            listening = ports_map.get(pid, []) if pid else []
            rows.append(
                {
                    "name": spec.name,
                    "display_name": spec.display_name,
                    "tier": spec.tier,
                    "is_gui": spec.is_gui,
                    "description": spec.description,
                    "exe_exists": spec.exe_path.exists(),
                    "exe_path": str(spec.exe_path),
                    "running": alive,
                    "status": "RUNNING" if alive else "STOPPED",
                    "pid": pid,
                    "cpu_percent": metrics["cpu_percent"],
                    "ram_mb": metrics["ram_mb"],
                    "uptime_sec": metrics["uptime_sec"],
                    "expected_ports": list(spec.ports),
                    "listening_ports": listening,
                    "window_visible": is_pid_window_visible(pid) if (alive and spec.is_gui and pid) else False,
                }
            )
        return rows

    def get_cluster_op(self) -> dict[str, Any]:
        with self._lock:
            return dict(self._cluster_op)

    def _set_op(self, **kwargs: Any) -> None:
        with self._lock:
            self._cluster_op.update(kwargs)

    def start_service(self, name: str) -> tuple[bool, str]:
        spec = SERVICE_BY_NAME.get(name)
        if spec is None:
            return False, f"Unknown service: {name}"
        if not spec.exe_path.exists():
            return False, f"Executable missing: {spec.exe_path}"

        pids = self._refresh_pids()
        if name in pids and self._sampler.sample(pids[name])["alive"]:
            return True, f"{name} already running (PID={pids[name]})"

        if spec.is_gui:
            si = subprocess.STARTUPINFO()
            si.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            si.wShowWindow = 5 if self._desired_gui_visible.get(name, False) else 0
            proc = subprocess.Popen(
                [str(spec.exe_path)],
                cwd=str(spec.work_dir),
                startupinfo=si,
            )
        else:
            proc = subprocess.Popen(
                [str(spec.exe_path)],
                cwd=str(spec.work_dir),
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                stdin=subprocess.DEVNULL,
                creationflags=CREATE_NO_WINDOW,
            )
            t = threading.Thread(
                target=self._pump_stdout,
                args=(spec.name, proc),
                name=f"stdout-{spec.name}",
                daemon=True,
            )
            t.start()

        with self._lock:
            self._procs[name] = proc
            self._pids[name] = proc.pid

        self._logs.append("Manager", f"Started {name} (PID={proc.pid})", source="manager")
        return True, f"Started {name} (PID={proc.pid})"

    def _pump_stdout(self, service: str, proc: subprocess.Popen[bytes]) -> None:
        stream = proc.stdout
        if stream is None:
            return
        try:
            for raw_line in iter(stream.readline, b""):
                text = raw_line.decode("cp949", errors="replace").rstrip("\r\n")
                if text:
                    self._logs.append(service, text, source="stdout")
        except Exception:
            pass
        finally:
            try:
                stream.close()
            except OSError:
                pass
            rc = proc.poll()
            if rc is not None:
                self._logs.append("Manager", f"{service} exited (code={rc})", source="manager", level="WARN" if rc else "INFO")

    def stop_service(self, name: str, timeout_sec: float | None = None) -> tuple[bool, str]:
        spec = SERVICE_BY_NAME.get(name)
        if spec is None:
            return False, f"Unknown service: {name}"

        pids = self._refresh_pids()
        pid = pids.get(name)
        if not pid:
            return True, f"{name} is already stopped"

        wait_limit = timeout_sec if timeout_sec is not None else (15.0 if name in ("GameServer", "GameDBManager", "AccountDBManager", "LogDBManager") else 8.0)
        self._logs.append("Manager", f"Signaling graceful shutdown for {name} (PID={pid})", source="manager")
        signal_graceful_shutdown(pid, is_gui=spec.is_gui)

        exited = wait_for_pid_exit(pid, wait_limit)
        if not exited:
            self._logs.append("Manager", f"{name} timed out after {wait_limit:.0f}s; terminating PID={pid}", source="manager", level="WARN")
            proc = self._procs.get(name)
            if proc is not None and proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=3)
            else:
                subprocess.run(["taskkill", "/PID", str(pid), "/T", "/F"], capture_output=True, creationflags=CREATE_NO_WINDOW)

        with self._lock:
            self._procs.pop(name, None)
            self._pids.pop(name, None)
        return True, f"Stopped {name}"

    def restart_service(self, name: str) -> tuple[bool, str]:
        ok, msg = self.stop_service(name)
        if not ok:
            return False, msg
        time.sleep(0.5)
        return self.start_service(name)

    def toggle_window(self, name: str, visible: bool) -> tuple[bool, str]:
        spec = SERVICE_BY_NAME.get(name)
        if spec is None or not spec.is_gui:
            return False, f"Service {name} does not expose a GUI window"
        self._desired_gui_visible[name] = bool(visible)
        pid = self._refresh_pids().get(name)
        if not pid:
            return True, f"Saved window preference ({'visible' if visible else 'hidden'})"
        ok = set_pid_window_visibility(pid, bool(visible))
        return ok, ("Updated window visibility" if ok else "Window handle not found yet")

    def _wait_for_ports(self, spec: ServiceSpec, timeout_sec: float = 5.0) -> None:
        if not spec.ports:
            return
        deadline = time.monotonic() + timeout_sec
        while time.monotonic() < deadline:
            pid = self._refresh_pids().get(spec.name)
            if not pid:
                return
            ports = get_listening_ports_by_pid().get(pid, [])
            if any(p in ports for p in spec.ports):
                return
            time.sleep(0.25)

    def start_all_async(self) -> tuple[bool, str]:
        if self.get_cluster_op()["active"]:
            return False, "Another cluster operation is already in progress"
        t = threading.Thread(target=self.start_all, name="cluster-start", daemon=True)
        t.start()
        return True, "Cluster startup initiated"

    def start_all(self) -> tuple[bool, str]:
        self._set_op(active=True, mode="starting", phase="Starting cluster services", progress=0, total=len(SERVICE_SPECS), remaining_sec=0, message="")
        try:
            for idx, spec in enumerate(SERVICE_SPECS, start=1):
                self._set_op(phase=f"Starting {spec.display_name}...", progress=idx - 1)
                ok, msg = self.start_service(spec.name)
                if not ok:
                    self._logs.append("Manager", f"Cluster boot error at {spec.name}: {msg}", source="manager", level="ERROR")
                    return False, msg
                self._wait_for_ports(spec, timeout_sec=5.0 if spec.tier <= 2 else 3.0)
                if spec.tier == 1:
                    time.sleep(0.6)
                self._set_op(progress=idx)
            self._set_op(phase="All services started", progress=len(SERVICE_SPECS))
            return True, "All services started"
        finally:
            self._set_op(active=False, mode="", phase="idle")

    def stop_all_async(self) -> tuple[bool, str]:
        if self.get_cluster_op()["active"]:
            return False, "Another cluster operation is already in progress"
        t = threading.Thread(target=self.stop_all, name="cluster-stop", daemon=True)
        t.start()
        return True, "Cluster shutdown initiated"

    def stop_all(self) -> tuple[bool, str]:
        self._set_op(active=True, mode="stopping", phase="Stopping cluster services", progress=0, total=len(SERVICE_SPECS), remaining_sec=0, message="")
        try:
            reverse_specs = list(reversed(SERVICE_SPECS))
            for idx, spec in enumerate(reverse_specs, start=1):
                self._set_op(phase=f"Stopping {spec.display_name}...", progress=idx - 1)
                self.stop_service(spec.name)
                self._set_op(progress=idx)
            return True, "All services stopped"
        finally:
            self._set_op(active=False, mode="", phase="idle")

    def graceful_restart_async(self, countdown_sec: int = 30, message: str = "Server restarting for maintenance", restart: bool = True) -> tuple[bool, str]:
        if self.get_cluster_op()["active"]:
            return False, "Another cluster operation is already in progress"
        self._graceful_cancel.clear()
        t = threading.Thread(
            target=self._run_graceful_restart,
            args=(max(0, int(countdown_sec)), message.strip() or "Server restarting", bool(restart)),
            name="cluster-graceful",
            daemon=True,
        )
        t.start()
        return True, f"Graceful {'restart' if restart else 'shutdown'} started ({countdown_sec}s countdown)"

    def cancel_graceful_restart(self) -> tuple[bool, str]:
        op = self.get_cluster_op()
        if not op["active"] or op["mode"] != "graceful":
            return False, "No active countdown to cancel"
        self._graceful_cancel.set()
        self._master.send_gm_order("/unblock")
        self._master.send_gm_order("/nt Server maintenance countdown has been cancelled.")
        self._logs.append("Manager", "Graceful restart cancelled by admin", source="manager", level="WARN")
        return True, "Countdown cancelled and logins unblocked"

    def _run_graceful_restart(self, countdown_sec: int, message: str, restart: bool) -> None:
        self._set_op(
            active=True,
            mode="graceful",
            phase="Maintenance lock & countdown",
            progress=0,
            total=len(SERVICE_SPECS),
            remaining_sec=countdown_sec,
            message=message,
        )
        try:
            self._master.send_gm_order("/block")
            announce_marks = {60, 45, 30, 15, 10, 5, 3, 2, 1}
            remaining = countdown_sec
            while remaining > 0:
                if self._graceful_cancel.is_set():
                    return
                self._set_op(remaining_sec=remaining, phase=f"Countdown broadcast ({remaining}s remaining)")
                if remaining in announce_marks or remaining == countdown_sec:
                    self._master.send_gm_order(f"/nt {message} in {remaining}s.")
                time.sleep(1.0)
                remaining -= 1

            if self._graceful_cancel.is_set():
                return

            self._set_op(remaining_sec=0, phase="Disconnecting online players cleanly (/out)...")
            self._master.send_gm_order("/nt Server shutting down now. Saving characters...")
            time.sleep(1.0)
            self._master.send_gm_order("/out")
            time.sleep(3.0)

            self._set_op(mode="stopping", phase="Stopping services in safe order...")
            reverse_specs = list(reversed(SERVICE_SPECS))
            for idx, spec in enumerate(reverse_specs, start=1):
                self._set_op(phase=f"Stopping {spec.display_name}...", progress=idx - 1)
                self.stop_service(spec.name)
                self._set_op(progress=idx)

            if restart:
                time.sleep(2.0)
                self._set_op(mode="starting", phase="Restarting cluster...", progress=0)
                for idx, spec in enumerate(SERVICE_SPECS, start=1):
                    self._set_op(phase=f"Starting {spec.display_name}...", progress=idx - 1)
                    ok, _ = self.start_service(spec.name)
                    if not ok:
                        break
                    self._wait_for_ports(spec, timeout_sec=5.0 if spec.tier <= 2 else 3.0)
                    if spec.tier == 1:
                        time.sleep(0.6)
                    self._set_op(progress=idx)
        finally:
            self._set_op(active=False, mode="", phase="idle", remaining_sec=0)
