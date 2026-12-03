"""Dynamic paths, single-process unified server topology, and runtime config parsers."""

from __future__ import annotations

from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import secrets
import shutil
from typing import Any


REPO_ROOT = Path(__file__).resolve().parents[2]
RUNTIME_DIR = REPO_ROOT / "runtime"
TOOLS_DIR = Path(__file__).resolve().parent
STATIC_DIR = TOOLS_DIR / "static"
LOG_DIR = RUNTIME_DIR / "logs"
MANAGER_CONFIG_PATH = TOOLS_DIR / "manager_config.json"
UNIFIED_CONFIG_PATH = RUNTIME_DIR / "GameServer" / "Config" / "UnifiedServer.json"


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
        name="GameServer",
        display_name="Luminary Unified Server",
        exe_rel="GameServer/Goonzu_Server.exe",
        work_rel="GameServer",
        ports=(4010, 5700, 9095),
        tier=1,
        is_gui=True,
        description="All-in-one server: FrontGateway (:5700), Auth+AccountDB, In-Process GameDB/LogDB, World (:4010), & Admin API (:9095)",
    ),
)

SERVICE_BY_NAME: dict[str, ServiceSpec] = {s.name: s for s in SERVICE_SPECS}

CONFIG_FILES: dict[str, Path] = {
    "unified_config": UNIFIED_CONFIG_PATH,
}

DEFAULT_MANAGER_CONFIG: dict[str, Any] = {
    "host": "127.0.0.1",
    "port": 9090,
    "patch_host": "0.0.0.0",
    "patch_port": 8080,
    "admin_host": "127.0.0.1",
    "admin_port": 9095,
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
    """Parse MasterServer/serverinfo.txt sections cleanly if present."""
    target = path or CONFIG_FILES.get("serverinfo") or (RUNTIME_DIR / "MasterServer" / "serverinfo.txt")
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
    """Parse LogDBManager/Setting.ini sections if present."""
    target = path or CONFIG_FILES.get("logdb_ini") or (RUNTIME_DIR / "LogDBManager" / "Setting.ini")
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


def _parse_version_history(path: Path | None = None) -> list[int]:
    if path is None and UNIFIED_CONFIG_PATH.exists():
        versions = load_unified_config().get("versions")
        if isinstance(versions, list) and versions:
            return [int(v) for v in versions]
    target = path or CONFIG_FILES.get("versioninfo") or (RUNTIME_DIR / "MasterServer" / "versioninfo.txt")
    if not target.exists():
        return [573]
    raw = target.read_bytes().decode("cp949", errors="replace")
    versions = [int(m.group(1)) for m in re.finditer(r"^\s*version\s*=\s*(\d+)", raw, re.I | re.M)]
    return versions or [573]


def parse_latest_version(path: Path | None = None) -> int | None:
    """Return latest version number from UnifiedServer.json or versioninfo.txt."""
    if path is None and UNIFIED_CONFIG_PATH.exists():
        ucfg = load_unified_config()
        versions = ucfg.get("versions") or []
        if isinstance(versions, list) and versions:
            try:
                return max(int(v) for v in versions)
            except Exception:
                pass
    target = path or CONFIG_FILES.get("versioninfo") or (RUNTIME_DIR / "MasterServer" / "versioninfo.txt")
    if not target.exists():
        return None
    raw = target.read_bytes().decode("cp949", errors="replace")
    versions = [int(m.group(1)) for m in re.finditer(r"^\s*version\s*=\s*(\d+)", raw, re.I | re.M)]
    return versions[-1] if versions else None


def load_unified_config(path: Path | None = None) -> dict[str, Any]:
    """Load UnifiedServer.json if present."""
    target = path or UNIFIED_CONFIG_PATH
    if not target.exists():
        return {}
    try:
        data = json.loads(target.read_text(encoding="utf-8", errors="replace"))
        return data if isinstance(data, dict) else {}
    except Exception:
        return {}


def save_unified_config(data: dict[str, Any], path: Path | None = None) -> dict[str, Any]:
    """Atomically write UnifiedServer.json."""
    target = path or UNIFIED_CONFIG_PATH
    target.parent.mkdir(parents=True, exist_ok=True)
    tmp = target.with_suffix(".json.tmp")
    tmp.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    os.replace(tmp, target)
    return data


def ensure_unified_config(path: Path | None = None) -> dict[str, Any]:
    """Create or normalize UnifiedServer.json from existing serverinfo.txt & manager defaults."""
    target = path or UNIFIED_CONFIG_PATH
    existing = load_unified_config(target)
    si = parse_serverinfo()
    secs = si.get("sections") or {}
    worlds = si.get("worlds") or []
    w0 = worlds[0] if worlds else {}
    m_sec = secs.get("masterserver", {})
    f_sec = secs.get("frontserver", {})
    a_db = secs.get("accountdb", {})
    g_sec = w0.get("gameserver", {})
    w_sec = w0.get("worldinfo", {})
    gdb_mgr = w0.get("gamedbmanager", {})
    g_db = w0.get("gamedb", {})
    l_db = w0.get("logdb", {})
    mcfg = load_manager_config()

    merged: dict[str, Any] = {
        "enabled": bool(existing.get("enabled", True)),
        "world_id": int(existing.get("world_id") or w_sec.get("WorldID") or 1),
        "world_name": str(existing.get("world_name") or w_sec.get("WorldName") or "Global"),
        "world_open_date": str(existing.get("world_open_date") or w_sec.get("WorldOpenDate") or "2026-01-01"),
        "server_id": int(existing.get("server_id") or g_sec.get("ServerID") or 100),
        "server_unique": int(existing.get("server_unique") or g_sec.get("ServerUnique") or 1),
        "public_ip": str(existing.get("public_ip") or g_sec.get("PublicIP") or f_sec.get("PublicIP") or "127.0.0.1"),
        "front_port": int(existing.get("front_port") or f_sec.get("ClientListenPort") or 5700),
        "game_port": int(existing.get("game_port") or g_sec.get("ClientListenPort") or 4010),
        "admin_bind": str(existing.get("admin_bind") or mcfg.get("admin_host") or "127.0.0.1"),
        "admin_port": int(existing.get("admin_port") or mcfg.get("admin_port") or 9095),
        "admin_token": str(existing.get("admin_token") or "") or secrets.token_hex(32),
        "gamedb_host": str(existing.get("gamedb_host") or "127.0.0.1"),
        "gamedb_port": int(existing.get("gamedb_port") or gdb_mgr.get("GameServerListenPort") or 9001),
        "in_process_gamedb": bool(existing.get("in_process_gamedb", True)),
        "service_area": str(existing.get("service_area") or m_sec.get("ServiceArea") or "ENGLISH"),
        "service_mode": str(existing.get("service_mode") or m_sec.get("ServiceMode") or "REAL"),
        "notice_text": str(existing.get("notice_text") or ""),
        "versions": existing.get("versions") if isinstance(existing.get("versions"), list) and existing.get("versions") else _parse_version_history(),
        "account_db": existing.get("account_db") or {
            "server": a_db.get("PrivateIP") or str(mcfg.get("db_server", r".\SQLEXPRESS")),
            "database": a_db.get("Database") or str(mcfg.get("account_db", "GZAccountDB")),
            "user": a_db.get("UserID") or str(mcfg.get("db_user", "GZServer")),
            "password": a_db.get("UserPW") or str(mcfg.get("db_password", "")),
            "procedure": "rsp_IDNumGet",
            "pool_size": 4,
        },
        "game_db": existing.get("game_db") or {
            "server": g_db.get("PrivateIP") or str(mcfg.get("db_server", r".\SQLEXPRESS")),
            "database": g_db.get("Database") or str(mcfg.get("game_db", "GoonzuSpecial01")),
            "user": g_db.get("UserID") or str(mcfg.get("db_user", "GZServer")),
            "password": g_db.get("UserPW") or str(mcfg.get("db_password", "")),
            "procedure": "",
            "pool_size": 5,
        },
        "log_db": existing.get("log_db") or {
            "server": l_db.get("PrivateIP") or str(mcfg.get("db_server", r".\SQLEXPRESS")),
            "database": l_db.get("Database") or str(mcfg.get("log_db", "GameLog")),
            "user": l_db.get("UserID") or str(mcfg.get("db_user", "GZServer")),
            "password": l_db.get("UserPW") or str(mcfg.get("db_password", "")),
            "procedure": l_db.get("LogProcedure") or "rsp_LogInsert",
            "pool_size": 1,
        },
    }
    if not target.exists() or not existing.get("admin_token") or "in_process_gamedb" not in existing:
        save_unified_config(merged, target)
    return merged


def read_config_file(key: str) -> tuple[str, str]:
    """Return (path_str, text_content) for an allowed config key."""
    path = CONFIG_FILES.get(key)
    if path is None:
        raise KeyError(f"Unknown config file key: {key}")
    if not path.exists():
        return str(path), ""
    if path.suffix.lower() == ".json":
        return str(path), path.read_text(encoding="utf-8", errors="replace")
    return str(path), path.read_bytes().decode("cp949", errors="replace")


def write_config_file(key: str, content: str) -> str:
    """Backup existing config file to .bak and write updated text."""
    path = CONFIG_FILES.get(key)
    if path is None:
        raise KeyError(f"Unknown config file key: {key}")
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists():
        shutil.copy2(path, path.with_suffix(path.suffix + ".bak"))
    if path.suffix.lower() == ".json":
        json.loads(content)
        path.write_text(content.replace("\r\n", "\n"), encoding="utf-8")
        return str(path)
    normalized = content.replace("\r\n", "\n").replace("\n", "\r\n")
    path.write_bytes(normalized.encode("cp949", errors="replace"))
    return str(path)


def sync_ip_and_paths(public_ip: str, private_ip: str | None = None, db_ip: str | None = None) -> dict[str, Any]:
    """Rewrite IPs and validate runtime ExecFile paths in UnifiedServer.json, serverinfo.txt, and Setting.ini."""
    pub = public_ip.strip()
    priv = (private_ip or pub).strip()
    db_host = (db_ip or priv).strip()
    if not pub:
        raise ValueError("public_ip must not be empty")

    ucfg = ensure_unified_config()
    ucfg["public_ip"] = pub
    for dbk in ("account_db", "game_db", "log_db"):
        if isinstance(ucfg.get(dbk), dict):
            ucfg[dbk]["server"] = db_host
    save_unified_config(ucfg)

    exec_map = {
        "gameserver": str(SERVICE_BY_NAME["GameServer"].exe_path),
        "gamedbmanager": str(RUNTIME_DIR / "GameDBManager" / "GameDBManager.exe"),
    }

    si_path = CONFIG_FILES.get("serverinfo")
    if si_path and si_path.exists():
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

    ini_path = CONFIG_FILES.get("logdb_ini")
    if ini_path and ini_path.exists():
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
