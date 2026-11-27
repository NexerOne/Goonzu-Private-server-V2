"""Dynamic paths, 8-service cluster topology, and runtime config parsers."""

from __future__ import annotations

from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import shutil
from typing import Any


REPO_ROOT = Path(__file__).resolve().parents[2]
RUNTIME_DIR = REPO_ROOT / "runtime"
TOOLS_DIR = Path(__file__).resolve().parent
STATIC_DIR = TOOLS_DIR / "static"
LOG_DIR = RUNTIME_DIR / "logs"
MANAGER_CONFIG_PATH = TOOLS_DIR / "manager_config.json"


@dataclass(frozen=True)
class ServiceSpec:
    """Static definition of a cluster executable."""

    name: str
    display_name: str
    exe_rel: str
    work_rel: str
    ports: tuple[int, ...]
    tier: int
    is_gui: bool = False
    description: str = ""

    @property
    def exe_path(self) -> Path:
        return RUNTIME_DIR / self.exe_rel

    @property
    def work_dir(self) -> Path:
        return RUNTIME_DIR / self.work_rel


SERVICE_SPECS: tuple[ServiceSpec, ...] = (
    ServiceSpec(
        name="ServerAgent",
        display_name="Server Agent",
        exe_rel="ServerAgent/ServerAgent.exe",
        work_rel="ServerAgent",
        ports=(6400, 6500),
        tier=1,
        description="Local IPC router between MasterServer and all services",
    ),
    ServiceSpec(
        name="MasterServer",
        display_name="Master Server",
        exe_rel="MasterServer/MasterServer.exe",
        work_rel="MasterServer",
        ports=(8200,),
        tier=1,
        description="Cluster coordinator, heartbeats, and GM/monitor gateway",
    ),
    ServiceSpec(
        name="LogDBManager",
        display_name="Log DB Manager",
        exe_rel="LogDBManager/LogDBManager.exe",
        work_rel="LogDBManager",
        ports=(8300,),
        tier=2,
        description="Game & audit log persistence worker",
    ),
    ServiceSpec(
        name="AccountDBManager",
        display_name="Account DB Manager",
        exe_rel="AccountDBManager/AccountDBManager.exe",
        work_rel="AccountDBManager",
        ports=(9100, 10001),
        tier=2,
        description="Account & admin login database broker",
    ),
    ServiceSpec(
        name="GameDBManager",
        display_name="Game DB Manager",
        exe_rel="GameDBManager/GameDBManager.exe",
        work_rel="GameDBManager",
        ports=(9001,),
        tier=2,
        description="World character, item, village, and economy DB broker",
    ),
    ServiceSpec(
        name="AuthServer",
        display_name="Auth Server",
        exe_rel="AuthServer/AuthServer.exe",
        work_rel="AuthServer",
        ports=(5600, 8700),
        tier=3,
        description="Player authentication & session verification",
    ),
    ServiceSpec(
        name="FrontServer",
        display_name="Front Server",
        exe_rel="FrontServer/FrontServer.exe",
        work_rel="FrontServer",
        ports=(5200, 5700),
        tier=3,
        description="Public client login gateway & world directory",
    ),
    ServiceSpec(
        name="GameServer",
        display_name="Game Server",
        exe_rel="GameServer/Goonzu_Server.exe",
        work_rel="GameServer",
        ports=(4010,),
        tier=4,
        is_gui=True,
        description="Primary Luminary world simulation server",
    ),
)

SERVICE_BY_NAME: dict[str, ServiceSpec] = {s.name: s for s in SERVICE_SPECS}

CONFIG_FILES: dict[str, Path] = {
    "serverinfo": RUNTIME_DIR / "MasterServer" / "serverinfo.txt",
    "versioninfo": RUNTIME_DIR / "MasterServer" / "versioninfo.txt",
    "accessip": RUNTIME_DIR / "MasterServer" / "accessip.txt",
    "logdb_ini": RUNTIME_DIR / "LogDBManager" / "Setting.ini",
    "patchinfo": RUNTIME_DIR / "FrontServer" / "PatchInfo.txt",
}

DEFAULT_MANAGER_CONFIG: dict[str, Any] = {
    "host": "127.0.0.1",
    "port": 9090,
    "patch_host": "0.0.0.0",
    "patch_port": 8080,
    "master_host": "127.0.0.1",
    "master_port": 8200,
    "world_id": 1,
    "db_server": r".\SQLEXPRESS",
    "db_user": "GZServer",
    "db_password": "um7aZd/",
    "account_db": "GZAccountDB",
    "game_db": "GoonzuSpecial01",
    "log_db": "GameLog",
}


def load_manager_config() -> dict[str, Any]:
    """Load manager settings merged with safe defaults."""
    cfg = dict(DEFAULT_MANAGER_CONFIG)
    if MANAGER_CONFIG_PATH.exists():
        try:
            loaded = json.loads(MANAGER_CONFIG_PATH.read_text(encoding="utf-8"))
            if isinstance(loaded, dict):
                cfg.update(loaded)
        except Exception:
            pass
    return cfg


def save_manager_config(data: dict[str, Any]) -> dict[str, Any]:
    """Persist manager settings and return normalized copy."""
    cfg = load_manager_config()
    for k in DEFAULT_MANAGER_CONFIG:
        if k in data and data[k] is not None:
            cfg[k] = data[k]
    MANAGER_CONFIG_PATH.write_text(json.dumps(cfg, indent=2) + "\n", encoding="utf-8")
    return cfg


def parse_serverinfo(path: Path | None = None) -> dict[str, Any]:
    """Parse MasterServer/serverinfo.txt sections cleanly."""
    target = path or CONFIG_FILES["serverinfo"]
    if not target.exists():
        return {"sections": {}, "worlds": []}
    raw = target.read_bytes().decode("cp949", errors="replace")
    sections: dict[str, dict[str, str]] = {}
    worlds: list[dict[str, dict[str, str]]] = []
    cur_name = ""
    cur_world: dict[str, dict[str, str]] | None = None

    for line in raw.splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("//"):
            continue
        if stripped.startswith("[") and stripped.endswith("]"):
            cur_name = stripped[1:-1].strip().lower()
            if cur_name == "worldinfo":
                cur_world = {"worldinfo": {}}
                worlds.append(cur_world)
                continue
            if cur_name in ("gameserver", "gamedbmanager", "gamedb", "logdb") and cur_world is not None:
                cur_world.setdefault(cur_name, {})
            else:
                sections.setdefault(cur_name, {})
            continue
        if "=" in stripped and cur_name:
            k, v = stripped.split("=", 1)
            k = k.strip()
            v = v.strip().strip('"')
            if cur_world is not None and cur_name in ("worldinfo", "gameserver", "gamedbmanager", "gamedb", "logdb"):
                cur_world[cur_name][k] = v
            else:
                sections.setdefault(cur_name, {})[k] = v
    return {"sections": sections, "worlds": worlds}


def parse_setting_ini(path: Path | None = None) -> dict[str, dict[str, str]]:
    """Parse LogDBManager/Setting.ini sections."""
    target = path or CONFIG_FILES["logdb_ini"]
    if not target.exists():
        return {}
    raw = target.read_bytes().decode("cp949", errors="replace")
    result: dict[str, dict[str, str]] = {}
    cur = ""
    for line in raw.splitlines():
        s = line.strip()
        if not s or s.startswith(";") or s.startswith("//"):
            continue
        if s.startswith("[") and s.endswith("]"):
            cur = s[1:-1].strip().upper()
            result.setdefault(cur, {})
        elif "=" in s and cur:
            k, v = s.split("=", 1)
            result[cur][k.strip()] = v.strip().strip('"')
    return result


def parse_latest_version(path: Path | None = None) -> int | None:
    """Return latest version number from versioninfo.txt."""
    target = path or CONFIG_FILES["versioninfo"]
    if not target.exists():
        return None
    raw = target.read_bytes().decode("cp949", errors="replace")
    versions = [int(m.group(1)) for m in re.finditer(r"^\s*version\s*=\s*(\d+)", raw, re.I | re.M)]
    return versions[-1] if versions else None


def read_config_file(key: str) -> tuple[str, str]:
    """Return (path_str, text_content) for an allowed config key."""
    path = CONFIG_FILES.get(key)
    if path is None:
        raise KeyError(f"Unknown config file key: {key}")
    if not path.exists():
        return str(path), ""
    return str(path), path.read_bytes().decode("cp949", errors="replace")


def write_config_file(key: str, content: str) -> str:
    """Backup existing config file to .bak and write updated text."""
    path = CONFIG_FILES.get(key)
    if path is None:
        raise KeyError(f"Unknown config file key: {key}")
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists():
        shutil.copy2(path, path.with_suffix(path.suffix + ".bak"))
    normalized = content.replace("\r\n", "\n").replace("\n", "\r\n")
    path.write_bytes(normalized.encode("cp949", errors="replace"))
    return str(path)


def sync_ip_and_paths(public_ip: str, private_ip: str | None = None, db_ip: str | None = None) -> dict[str, Any]:
    """Rewrite IPs and validate runtime ExecFile paths in serverinfo.txt and Setting.ini."""
    pub = public_ip.strip()
    priv = (private_ip or pub).strip()
    db_host = (db_ip or priv).strip()
    if not pub:
        raise ValueError("public_ip must not be empty")

    # Mapping of section -> target ExecFile
    exec_map = {
        "masterserver": str(SERVICE_BY_NAME["MasterServer"].exe_path),
        "frontserver": str(SERVICE_BY_NAME["FrontServer"].exe_path),
        "authserver": str(SERVICE_BY_NAME["AuthServer"].exe_path),
        "accountdbmanager": str(SERVICE_BY_NAME["AccountDBManager"].exe_path),
        "gameserver": str(SERVICE_BY_NAME["GameServer"].exe_path),
        "gamedbmanager": str(SERVICE_BY_NAME["GameDBManager"].exe_path),
    }

    si_path = CONFIG_FILES["serverinfo"]
    if si_path.exists():
        shutil.copy2(si_path, si_path.with_suffix(".txt.bak"))
        lines = si_path.read_bytes().decode("cp949", errors="replace").splitlines()
        out: list[str] = []
        section = ""
        for line in lines:
            st = line.strip()
            if st.startswith("[") and st.endswith("]"):
                section = st[1:-1].strip().lower()
                out.append(line)
                continue
            if "=" in line and not st.startswith("//"):
                k, _ = line.split("=", 1)
                kl = k.strip().lower()
                is_db = section in ("accountdb", "gamedb", "logdb")
                if kl == "publicip":
                    val = db_host if is_db else pub
                    out.append(f"{k.rstrip()}\t= {val}")
                    continue
                if kl == "privateip":
                    val = db_host if is_db else priv
                    out.append(f"{k.rstrip()}\t= {val}")
                    continue
                if kl == "execfile" and section in exec_map:
                    out.append(f'{k.rstrip()}\t= "{exec_map[section]}"')
                    continue
            out.append(line)
        si_path.write_bytes(("\r\n".join(out) + "\r\n").encode("cp949", errors="replace"))

    ini_path = CONFIG_FILES["logdb_ini"]
    if ini_path.exists():
        shutil.copy2(ini_path, ini_path.with_suffix(".ini.bak"))
        lines = ini_path.read_bytes().decode("cp949", errors="replace").splitlines()
        out = []
        for line in lines:
            if re.match(r"^\s*ServerIP\s*=", line, re.I):
                out.append(f'ServerIP = "{db_host}"')
            else:
                out.append(line)
        ini_path.write_bytes(("\r\n".join(out) + "\r\n").encode("cp949", errors="replace"))

    return {"public_ip": pub, "private_ip": priv, "db_ip": db_host, "exec_paths": exec_map}


def read_live_telemetry() -> dict[str, Any] | None:
    """Read atomic GameServer LiveTelemetry.json if present."""
    path = SERVICE_BY_NAME["GameServer"].work_dir / "Config" / "LiveTelemetry.json"
    if not path.exists():
        return None
    try:
        raw = path.read_bytes().decode("utf-8", errors="replace")
        return json.loads(raw)
    except Exception:
        return None
