"""HTTP REST API, SSE event stream, and static dashboard server."""

from __future__ import annotations

from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import mimetypes
import os
from pathlib import Path
import queue
import re
import socket
import subprocess
import sys
import threading
import time
from typing import Any
from urllib.parse import parse_qs, unquote, urlparse

from .admin_client import AdminApiClient
from .config import (
    CONFIG_FILES,
    LOG_DIR,
    REPO_ROOT,
    RUNTIME_DIR,
    STATIC_DIR,
    ensure_unified_config,
    load_manager_config,
    load_unified_config,
    parse_latest_version,
    parse_serverinfo,
    parse_setting_ini,
    read_config_file,
    read_live_telemetry,
    save_manager_config,
    sync_ip_and_paths,
    write_config_file,
)
from .box_manager import BoxDropManager
from .content_manager import ContentVisibilityManager, MapEditorManager
from .db_client import DbClient
from .event_scheduler import EventScheduler
from .game_data import GameDataService
from .gm_catalog import GM_COMMANDS
from .item_editor import ItemStatEditor
from .log_aggregator import LogAggregator
from .patch_server import (
    MANIFEST_PATH,
    create_patch_http_server,
    get_manifest,
    get_primary_lan_ip,
    rebuild_manifest,
    resolve_patch_file,
)
from .process_manager import ProcessManager


MANAGER_BUILD = "2026-12-03-v13"  # v13: GM catalog pruned to real orders; gm-order result honoured

DORMANCY_CATALOG: tuple[dict[str, Any], ...] = (
    # Welcome Boxes (SystemReward / SelectBox, 30d claim window)
    {"category": "Welcome Box", "item_unique": 13353, "name": "Amor Box", "cost_pts": None, "notes": "Grants selectable Cast Iron Armor set (794, 694, 884, 1612)"},
    {"category": "Welcome Box", "item_unique": 13354, "name": "Weapon Box", "cost_pts": None, "notes": "Grants selectable Developed Iron Weapon (381, 89, 181, 477, 577, 281)"},
    # Auto-Scaling Dormancy Equipment (30d duration, scales up to Lv 105/110)
    {"category": "Scaling Armor", "item_unique": 794, "name": "Cast Iron Helmet", "cost_pts": None, "notes": "Unsealed 30d helmet; stats scale with character level"},
    {"category": "Scaling Armor", "item_unique": 694, "name": "Cast Iron Armor", "cost_pts": None, "notes": "Unsealed 30d armor; stats scale with character level"},
    {"category": "Scaling Armor", "item_unique": 884, "name": "Cast Iron Belt", "cost_pts": None, "notes": "Unsealed 30d belt; stats scale with character level"},
    {"category": "Scaling Armor", "item_unique": 1612, "name": "Cast Iron Shoes", "cost_pts": None, "notes": "Unsealed 30d shoes; stats scale with character level"},
    {"category": "Scaling Weapon", "item_unique": 89, "name": "Developed Iron Sword", "cost_pts": None, "notes": "Unsealed 30d sword; scales with character level"},
    {"category": "Scaling Weapon", "item_unique": 181, "name": "Developed Iron Spear", "cost_pts": None, "notes": "Unsealed 30d spear; scales with character level"},
    {"category": "Scaling Weapon", "item_unique": 281, "name": "Developed Iron Cane", "cost_pts": None, "notes": "Unsealed 30d cane; scales with character level"},
    {"category": "Scaling Weapon", "item_unique": 381, "name": "Developed Iron Axe", "cost_pts": None, "notes": "Unsealed 30d axe; scales with character level"},
    {"category": "Scaling Weapon", "item_unique": 477, "name": "Developed Iron Bow", "cost_pts": None, "notes": "Unsealed 30d bow; scales with character level"},
    {"category": "Scaling Weapon", "item_unique": 577, "name": "Developed Iron Gun", "cost_pts": None, "notes": "Unsealed 30d gun; scales with character level"},
    # Dormancy Point Shop (1 point per online hour)
    {"category": "Point Shop", "item_unique": 24000, "name": "Teleportation", "cost_pts": 1, "notes": "Point shop reward (1 pt)"},
    {"category": "Point Shop", "item_unique": 3857, "name": "Chocolate Liquor", "cost_pts": 2, "notes": "Point shop reward (2 pts)"},
    {"category": "Point Shop", "item_unique": 13353, "name": "Amor Box", "cost_pts": 3, "notes": "Point shop reward (3 pts)"},
    {"category": "Point Shop", "item_unique": 15910, "name": "Old-fashioned Bag [7d]", "cost_pts": 5, "notes": "Point shop reward (5 pts)"},
    {"category": "Point Shop", "item_unique": 5750, "name": "Gray Wolf Medal", "cost_pts": 35, "notes": "Point shop reward (35 pts)"},
    {"category": "Point Shop", "item_unique": 24096, "name": "Weekly Teleport Ticket [7d]", "cost_pts": 50, "notes": "Point shop reward (50 pts)"},
    {"category": "Point Shop", "item_unique": 13824, "name": "Luna Doll", "cost_pts": 60, "notes": "Point shop reward (60 pts)"},
    {"category": "Point Shop", "item_unique": 15917, "name": "Small Racoon Bag [30d]", "cost_pts": 60, "notes": "Point shop reward (60 pts)"},
    {"category": "Point Shop", "item_unique": 24112, "name": "Infinity Box Ticket [7d]", "cost_pts": 96, "notes": "Point shop reward (96 pts)"},
    {"category": "Point Shop", "item_unique": 25740, "name": "Enigma Random Box", "cost_pts": 145, "notes": "Point shop reward (145 pts)"},
)


def _write_dormancy_config_ini(cfg: dict[str, Any]) -> Path:
    """Persist runtime/GameServer/Config/DormancyConfig.ini for GameServer reloads/restarts."""
    ini_path = RUNTIME_DIR / "GameServer" / "Config" / "DormancyConfig.ini"
    ini_path.parent.mkdir(parents=True, exist_ok=True)
    text = (
        f"Enabled={1 if cfg.get('enabled') else 0}\n"
        f"Start={cfg.get('start_date', '2026-01-01')}\n"
        f"End={cfg.get('end_date', '2099-12-31')}\n"
        f"DurationDays={int(cfg.get('duration_days', 30) or 30)}\n"
    )
    ini_path.write_text(text, encoding="ascii")
    return ini_path


class ManagerContext:
    """Holds shared backend services for HTTP handlers."""

    def __init__(self, master_host: str | None = None, master_port: int | None = None) -> None:
        cfg = load_manager_config()
        ucfg = ensure_unified_config()
        self.logs = LogAggregator(LOG_DIR, RUNTIME_DIR)
        self.master = AdminApiClient(
            host=master_host or str(ucfg.get("admin_bind") or cfg.get("admin_host") or "127.0.0.1"),
            port=int(master_port or ucfg.get("admin_port") or cfg.get("admin_port") or 9095),
            token_getter=lambda: str(load_unified_config().get("admin_token") or ""),
            logs=self.logs,
            world_id=int(ucfg.get("world_id", cfg.get("world_id", 1))),
        )
        self.procs = ProcessManager(self.logs, self.master)
        self.db = DbClient()
        self.events = EventScheduler(self.master, self.logs)
        self.game_data = GameDataService()
        self.boxes = BoxDropManager(item_catalog=self.game_data.items)
        self.item_editor = ItemStatEditor(item_catalog=self.game_data.items)
        self.content = ContentVisibilityManager()
        self.map_editor = MapEditorManager()
        self._httpd: ThreadingHTTPServer | None = None
        self._patch_httpd: ThreadingHTTPServer | None = None
        self._patch_thread: threading.Thread | None = None
        self._patch_host: str = str(cfg.get("patch_host", "0.0.0.0"))
        self._patch_port: int = int(cfg.get("patch_port", 8080))
        self._patch_error: str | None = None

    def start_patch_server(self, host: str | None = None, port: int | None = None) -> bool:
        """Start dedicated LAN HTTP patch server on 0.0.0.0:8080 (or configured port)."""
        if self._patch_httpd is not None:
            return True
        bind_host = host if host is not None else self._patch_host
        bind_port = port if port is not None else self._patch_port
        try:
            srv = create_patch_http_server(bind_host, bind_port)
        except OSError as exc:
            self._patch_error = str(exc)
            self.logs.append("Manager", f"Failed binding LAN Patch Server on {bind_host}:{bind_port}: {exc}", source="manager", level="WARN")
            return False
        self._patch_httpd = srv
        self._patch_host = bind_host
        self._patch_port = srv.server_address[1]
        self._patch_error = None
        self._patch_thread = threading.Thread(target=srv.serve_forever, name="lan-patch-http", daemon=True)
        self._patch_thread.start()
        self.logs.append("Manager", f"LAN Patch Server listening on http://{get_primary_lan_ip()}:{self._patch_port}/patch/manifest.json", source="manager")
        return True

    def stop_patch_server(self) -> None:
        if self._patch_httpd is not None:
            try:
                self._patch_httpd.shutdown()
                self._patch_httpd.server_close()
            except Exception:
                pass
            self._patch_httpd = None
            self._patch_thread = None

    def get_patch_status(self) -> dict[str, Any]:
        m = get_manifest()
        lan_ip = get_primary_lan_ip()
        return {
            "ok": True,
            "version": m.get("version"),
            "generated_at": m.get("generated_at"),
            "updated_at": m.get("generated_at"),
            "file_count": m.get("file_count", 0),
            "total_bytes": m.get("total_bytes", 0),
            "delete_count": len(m.get("delete_files", [])),
            "manifest_path": str(MANIFEST_PATH),
            "patch_running": self._patch_httpd is not None,
            "patch_host": self._patch_host,
            "patch_port": self._patch_port,
            "patch_url": f"http://{lan_ip}:{self._patch_port}/patch/manifest.json",
            "patch_error": self._patch_error,
        }

    def build_status(self) -> dict[str, Any]:
        services = self.procs.get_services_status()
        running_count = sum(1 for s in services if s["running"])
        total_cpu = round(sum(float(s["cpu_percent"]) for s in services), 1)
        total_ram = round(sum(float(s["ram_mb"]) for s in services), 1)
        game_live = read_live_telemetry()
        master_snap = self.master.get_snapshot()
        db_health = self.db.get_health(force=False)
        op = self.procs.get_cluster_op()

        game_running = any(s["name"] == "GameServer" and s["running"] for s in services)
        maint_state = game_live.get("maintenance_state", -1) if game_live else -1

        if op["active"]:
            cluster_state = op["mode"].upper()
        elif running_count == 0:
            cluster_state = "OFFLINE"
        elif game_running and maint_state == 2:
            cluster_state = "MAINTENANCE"
        elif running_count == len(services) and (not game_live or game_live.get("db_init_complete", True)):
            cluster_state = "ONLINE"
        else:
            cluster_state = "PARTIAL"

        # Merge FPS / users / DB latency from GameServer LiveTelemetry + MasterServer refresh
        world0 = ((master_snap.get("refresh") or {}).get("worlds") or [{}])[0] if master_snap.get("refresh") else {}
        fps = (game_live or {}).get("fps") if game_live else world0.get("fps", 0)
        user_count = (game_live or {}).get("user_count") if game_live else world0.get("user_num", 0)
        max_user_count = (game_live or {}).get("max_user_count") if game_live else world0.get("max_user_num", 0)
        npc_count = (game_live or {}).get("npc_count") if game_live else world0.get("npc_num", 0)
        db_latency = (game_live or {}).get("db_latency") if game_live else world0.get("db_latency", 0)

        return {
            "timestamp": time.time(),
            "manager_build": MANAGER_BUILD,
            "cluster_state": cluster_state,
            "running_count": running_count,
            "total_count": len(services),
            "total_cpu_percent": total_cpu,
            "total_ram_mb": total_ram,
            "operation": op,
            "services": services,
            "telemetry": {
                "fps": int(fps or 0),
                "user_count": int(user_count or 0),
                "max_user_count": int(max_user_count or 0),
                "npc_count": int(npc_count or 0),
                "db_latency_ms": int(db_latency or 0),
                "maintenance_mode": maint_state == 2,
                "bonus_exp": bool((game_live or {}).get("bonus_exp", False)),
                "bonus_make": bool((game_live or {}).get("bonus_make", False)),
                "bonus_exp_pct": int((game_live or {}).get("bonus_exp_pct", 100) or 100),
                "bonus_make_pct": int((game_live or {}).get("bonus_make_pct", 100) or 100),
                "auto_bonus_disabled": bool((game_live or {}).get("auto_bonus_disabled", True)),
                "black_war_active": bool((game_live or {}).get("black_war_active", False)),
                "black_war_left_sec": int((game_live or {}).get("black_war_left_sec", 0) or 0),
                "black_war_left_units": int((game_live or {}).get("black_war_left_units", 0) or 0),
                "db_init_complete": bool((game_live or {}).get("db_init_complete", False)),
                "players": (game_live or {}).get("players", []),
            },
            "event_schedule": self.events.get_status(game_live),
            "master_protocol": master_snap,
            "db_health": db_health,
            "game_version": parse_latest_version(),
        }

    def close(self) -> None:
        self.events.stop()
        self.stop_patch_server()
        self.master.stop()
        self.logs.stop()

    def attach_httpd(self, httpd: ThreadingHTTPServer) -> None:
        self._httpd = httpd

    def schedule_self_restart(self) -> None:
        """Close sockets and spawn a fresh background Server Manager instance."""
        def _worker() -> None:
            time.sleep(0.35)
            try:
                self.close()
                if self._httpd is not None:
                    self._httpd.shutdown()
                    self._httpd.server_close()
            except Exception:
                pass
            flags = 0
            if os.name == "nt":
                flags = (
                    getattr(subprocess, "DETACHED_PROCESS", 0)
                    | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)
                    | getattr(subprocess, "CREATE_NO_WINDOW", 0)
                )
            exe = sys.executable
            if os.name == "nt" and exe.lower().endswith("python.exe"):
                pw = Path(exe).with_name("pythonw.exe")
                if pw.is_file():
                    exe = str(pw)
            subprocess.Popen([exe, "-m", "tools.server_manager"], cwd=str(REPO_ROOT), creationflags=flags)
            os._exit(0)

        threading.Thread(target=_worker, name="manager-self-restart", daemon=True).start()


def make_handler(ctx: ManagerContext):
    """Create HTTP request handler bound to ManagerContext."""

    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, format: str, *args: Any) -> None:  # noqa: A002
            return

        def _send_json(self, payload: Any, status: int = 200) -> None:
            body = json.dumps(payload).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def _read_json(self) -> dict[str, Any]:
            length = int(self.headers.get("Content-Length", "0") or 0)
            if length <= 0:
                return {}
            raw = self.rfile.read(length)
            data = json.loads(raw.decode("utf-8"))
            return data if isinstance(data, dict) else {}

        def do_GET(self) -> None:  # noqa: N802
            parsed = urlparse(self.path)
            path = parsed.path
            qs = parse_qs(parsed.query)

            if path == "/api/status":
                self._send_json(ctx.build_status())
                return

            if path == "/api/events":
                self._handle_sse()
                return

            if path == "/api/logs":
                service = (qs.get("service") or ["all"])[0]
                level = (qs.get("level") or ["ALL"])[0]
                q = (qs.get("q") or [""])[0]
                since_id = int((qs.get("since_id") or ["0"])[0] or 0)
                limit = int((qs.get("limit") or ["300"])[0] or 300)
                entries = ctx.logs.query(service=service, level=level, q=q, since_id=since_id, limit=limit)
                self._send_json({"entries": entries})
                return

            if path == "/api/logs/download":
                entries = ctx.logs.query(limit=4000)
                txt = "\n".join(f"[{e['ts']}] [{e['service']}] [{e['level']}] {e['message']}" for e in entries) + "\n"
                raw = txt.encode("utf-8")
                self.send_response(HTTPStatus.OK)
                self.send_header("Content-Type", "text/plain; charset=utf-8")
                self.send_header("Content-Disposition", 'attachment; filename="goonzu_cluster.log"')
                self.send_header("Content-Length", str(len(raw)))
                self.end_headers()
                self.wfile.write(raw)
                return

            if path == "/api/players":
                live = read_live_telemetry() or {}
                self._send_json({"players": live.get("players", [])})
                return

            if path == "/api/db/health":
                force = (qs.get("force") or ["0"])[0] == "1"
                self._send_json(ctx.db.get_health(force=force))
                return

            if path == "/api/db/accounts":
                q = (qs.get("q") or [""])[0]
                self._send_json(ctx.db.list_accounts(query=q))
                return

            if path == "/api/db/characters":
                q = (qs.get("q") or [""])[0]
                self._send_json(ctx.db.list_characters(query=q))
                return

            if path == "/api/gm/catalog":
                self._send_json({"ok": True, "commands": GM_COMMANDS})
                return

            if path == "/api/events/schedule":
                self._send_json({"ok": True, **ctx.events.get_status(read_live_telemetry())})
                return

            if path == "/api/game/items":
                q = (qs.get("q") or [""])[0]
                limit = int((qs.get("limit") or ["80"])[0] or 80)
                items = ctx.game_data.items.search(q, limit=limit)
                self._send_json({"ok": True, "items": items})
                return

            if path == "/api/skills":
                self._send_json({"ok": True, "skills": ctx.game_data.skills.list_skills()})
                return

            if path == "/api/db/character-skills":
                cname = (qs.get("name") or [""])[0].strip()
                res = ctx.db.get_character_skills(cname)
                if res.get("ok"):
                    enriched = []
                    for row in res.get("skills", []):
                        meta = ctx.game_data.skills.get(int(row["skill_unique"])) or {}
                        enriched.append(
                            {
                                **row,
                                "name": meta.get("name", f"Skill #{row['skill_unique']}"),
                                "code": meta.get("code", ""),
                                "category": meta.get("category", "Other"),
                            }
                        )
                    res["skills"] = enriched
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/boxes":
                q = (qs.get("q") or [""])[0]
                flt = (qs.get("filter") or ["all"])[0]
                self._send_json(ctx.boxes.list_boxes(query=q, box_filter=flt))
                return

            if path == "/api/boxes/detail":
                try:
                    uid = int((qs.get("box_unique") or ["0"])[0] or 0)
                except ValueError:
                    self._send_json({"ok": False, "error": "Invalid box_unique"}, status=400)
                    return
                res = ctx.boxes.get_box_detail(uid)
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/item-editor/files":
                self._send_json(ctx.item_editor.list_files())
                return

            if path == "/api/item-editor/items":
                q = (qs.get("q") or [""])[0]
                fn = (qs.get("file") or [""])[0]
                cat = (qs.get("category") or [""])[0]
                prem = (qs.get("premium_only") or ["0"])[0] in ("1", "true", "yes")
                try:
                    limit = int((qs.get("limit") or ["150"])[0] or 150)
                except ValueError:
                    limit = 150
                self._send_json(
                    ctx.item_editor.list_items(query=q, file_name=fn, category=cat, premium_only=prem, limit=limit)
                )
                return

            if path == "/api/item-editor/item":
                try:
                    uid = int((qs.get("unique") or ["0"])[0] or 0)
                except ValueError:
                    self._send_json({"ok": False, "error": "Invalid unique"}, status=400)
                    return
                fn = (qs.get("file") or [""])[0]
                res = ctx.item_editor.get_item(uid, file_name=fn)
                self._send_json(res, status=200 if res.get("ok") else 404)
                return

            if path == "/api/npc-shops":
                try:
                    self._send_json(ctx.game_data.shops.get_shops())
                except Exception as exc:
                    self._send_json({"ok": False, "error": str(exc)}, status=500)
                return

            if path == "/api/towns":
                self._send_json(ctx.db.list_towns())
                return

            if path == "/api/towns/detail":
                try:
                    vu = int((qs.get("village_unique") or ["0"])[0] or 0)
                except ValueError:
                    self._send_json({"ok": False, "error": "Invalid village_unique"}, status=400)
                    return
                res = ctx.db.get_town_detail(vu)
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/events/dormancy":
                res = ctx.db.get_dormancy_config()
                res["items"] = list(DORMANCY_CATALOG)
                self._send_json(res)
                return

            if path == "/api/config":
                self._send_json(
                    {
                        "manager": load_manager_config(),
                        "serverinfo": parse_serverinfo(),
                        "setting_ini": parse_setting_ini(),
                        "latest_version": parse_latest_version(),
                        "files": {k: str(v) for k, v in CONFIG_FILES.items()},
                    }
                )
                return

            if path == "/api/config/file":
                key = (qs.get("key") or ["serverinfo"])[0]
                try:
                    fpath, content = read_config_file(key)
                    self._send_json({"ok": True, "key": key, "path": fpath, "content": content})
                except KeyError as exc:
                    self._send_json({"ok": False, "error": str(exc)}, status=404)
                return

            if path == "/api/patch/status":
                self._send_json(ctx.get_patch_status())
                return

            if path == "/api/visibility/summary":
                self._send_json(ctx.content.get_summary())
                return

            if path == "/api/visibility/items":
                q = (qs.get("q") or [""])[0]
                cat = (qs.get("category") or [""])[0]
                hidden_only = (qs.get("hidden_only") or ["0"])[0] in ("1", "true", "yes")
                limit = int((qs.get("limit") or ["150"])[0] or 150)
                self._send_json(ctx.content.list_items(query=q, category=cat, hidden_only=hidden_only, limit=limit))
                return

            if path == "/api/visibility/mobs":
                q = (qs.get("q") or [""])[0]
                hidden_only = (qs.get("hidden_only") or ["0"])[0] in ("1", "true", "yes")
                limit = int((qs.get("limit") or ["150"])[0] or 150)
                self._send_json(ctx.content.list_mobs(query=q, hidden_only=hidden_only, limit=limit))
                return

            if path == "/api/visibility/hunting-grounds":
                q = (qs.get("q") or [""])[0]
                hidden_only = (qs.get("hidden_only") or ["0"])[0] in ("1", "true", "yes")
                self._send_json(ctx.content.list_hunting_grounds(query=q, hidden_only=hidden_only))
                return

            if path == "/api/map-editor/status":
                self._send_json(ctx.map_editor.get_status())
                return

            if path == "/api/map-editor/maps":
                q = (qs.get("q") or [""])[0]
                self._send_json(ctx.map_editor.list_maps(query=q))
                return

            if path == "/api/map-editor/gates":
                raw_mi = (qs.get("map_index") or [""])[0].strip()
                map_idx: int | None = None
                if raw_mi:
                    try:
                        map_idx = int(raw_mi)
                    except ValueError:
                        self._send_json({"ok": False, "error": "Invalid map_index"}, status=400)
                        return
                self._send_json(ctx.map_editor.list_gates(map_index=map_idx))
                return

            if path == "/patch/manifest.json":
                self._send_json(get_manifest())
                return

            if path.startswith("/patch/files/"):
                rel = unquote(path[len("/patch/files/") :])
                target = resolve_patch_file(rel)
                if target is None:
                    self._send_json({"ok": False, "error": "Patch file not found"}, status=404)
                    return
                size = target.stat().st_size
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Length", str(size))
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                with target.open("rb") as f:
                    while True:
                        chunk = f.read(256 * 1024)
                        if not chunk:
                            break
                        self.wfile.write(chunk)
                return

            self._serve_static(path)

        def do_POST(self) -> None:  # noqa: N802
            parsed = urlparse(self.path)
            path = parsed.path
            try:
                body = self._read_json()
            except Exception as exc:
                self._send_json({"ok": False, "error": f"Invalid JSON: {exc}"}, status=400)
                return

            if path == "/api/cluster/start":
                ok, msg = ctx.procs.start_all_async()
                self._send_json({"ok": ok, "message": msg}, status=200 if ok else 409)
                return

            if path == "/api/cluster/stop":
                ok, msg = ctx.procs.stop_all_async()
                self._send_json({"ok": ok, "message": msg}, status=200 if ok else 409)
                return

            if path == "/api/cluster/restart":
                ok, msg = ctx.procs.graceful_restart_async(countdown_sec=0, message="Server restarting", restart=True)
                self._send_json({"ok": ok, "message": msg}, status=200 if ok else 409)
                return

            if path == "/api/cluster/graceful-restart":
                sec = int(body.get("countdown_sec", 30))
                msg_text = str(body.get("message", "Server restarting for maintenance"))
                restart = bool(body.get("restart", True))
                ok, msg = ctx.procs.graceful_restart_async(countdown_sec=sec, message=msg_text, restart=restart)
                self._send_json({"ok": ok, "message": msg}, status=200 if ok else 409)
                return

            if path == "/api/cluster/graceful-cancel":
                ok, msg = ctx.procs.cancel_graceful_restart()
                self._send_json({"ok": ok, "message": msg})
                return

            if path.startswith("/api/service/"):
                parts = [p for p in path.split("/") if p]
                if len(parts) == 4:
                    _, _, svc_name, action = parts
                    if action == "start":
                        ok, msg = ctx.procs.start_service(svc_name)
                    elif action == "stop":
                        ok, msg = ctx.procs.stop_service(svc_name)
                    elif action == "restart":
                        ok, msg = ctx.procs.restart_service(svc_name)
                    elif action == "window":
                        ok, msg = ctx.procs.toggle_window(svc_name, bool(body.get("visible", True)))
                    else:
                        self._send_json({"ok": False, "error": "Unknown service action"}, status=404)
                        return
                    self._send_json({"ok": ok, "message": msg}, status=200 if ok else 400)
                    return

            if path == "/api/logs/clear":
                ctx.logs.clear()
                self._send_json({"ok": True})
                return

            if path == "/api/admin/announce":
                message = str(body.get("message", "")).strip()
                if not message:
                    self._send_json({"ok": False, "error": "Message cannot be empty"}, status=400)
                    return
                mode = "ntadmin" if body.get("mode") == "ntadmin" else "nt"
                ok, msg = ctx.master.send_gm_order(f"/{mode} {message}")
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/admin/maintenance":
                enabled = bool(body.get("enabled", True))
                ok, msg = ctx.master.send_gm_order("/block" if enabled else "/unblock")
                if ok and enabled and body.get("kick_all"):
                    ctx.master.send_gm_order("/out")
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/admin/bonus":
                btype = str(body.get("type", "exp")).lower()
                enabled = bool(body.get("enabled", True))
                percent = body.get("percent")
                if btype == "exp":
                    cmd = f"/sbonus {int(percent)}" if (enabled and percent is not None) else ("/sbonus" if enabled else "/ebonus")
                elif btype == "make":
                    cmd = f"/smakebonus {int(percent)}" if (enabled and percent is not None) else ("/smakebonus" if enabled else "/emakebonus")
                else:
                    self._send_json({"ok": False, "error": "Unsupported bonus type"}, status=400)
                    return
                ok, msg = ctx.master.send_gm_order(cmd)
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/events/schedule":
                ok, res = ctx.events.update_schedule(body)
                if not ok:
                    self._send_json({"ok": False, "error": str(res)}, status=400)
                    return
                self._send_json({"ok": True, **res})
                return

            if path == "/api/events/trigger":
                ev_key = str(body.get("event", "")).strip()
                action = str(body.get("action", "start")).strip().lower()
                if action == "start":
                    dur = body.get("duration_min")
                    pct = body.get("bonus_pct")
                    ok, msg = ctx.events.trigger_event(
                        ev_key,
                        duration_min=int(dur) if dur is not None and str(dur) != "" else None,
                        bonus_pct=int(pct) if pct is not None and str(pct) != "" else None,
                        scheduled=False,
                    )
                elif action == "stop":
                    ok, msg = ctx.events.stop_event(ev_key, reason="Manual stop")
                else:
                    self._send_json({"ok": False, "error": "Action must be start or stop"}, status=400)
                    return
                self._send_json({"ok": ok, "message": msg}, status=200 if ok else 400)
                return

            if path == "/api/admin/player/kick":
                name = str(body.get("name", "")).strip().replace(" ", "_")
                if not name:
                    self._send_json({"ok": False, "error": "Character name required"}, status=400)
                    return
                ok, msg = ctx.master.send_gm_order(f"/userkick {name}")
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/admin/player/ban":
                name = str(body.get("name", "")).strip().replace(" ", "_")
                days = int(body.get("days", 1))
                reason = str(body.get("reason", "Admin ban")).strip() or "Admin ban"
                if not name:
                    self._send_json({"ok": False, "error": "Character name required"}, status=400)
                    return
                ok, msg = ctx.master.send_gm_order(f"/userblock {name} {days} {reason}")
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/admin/player/unban":
                name = str(body.get("name", "")).strip().replace(" ", "_")
                if not name:
                    self._send_json({"ok": False, "error": "Character name required"}, status=400)
                    return
                ok, msg = ctx.master.send_gm_order(f"/userunblock {name}")
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/admin/reload":
                target = str(body.get("target", "all")).strip().lower()
                if target == "master":
                    ok, msg = ctx.master.reload_config()
                else:
                    # The server has no "/reload <target>" GM order at all (no GMInfo.dat
                    # row, no dispatcher branch), so every non-master target used to report
                    # a failure anyway. Restarting the GameServer is the only way these
                    # data catalogs get re-read.
                    self._send_json(
                        {
                            "ok": False,
                            "error": "No live /reload order exists on this server; "
                                     "restart GameServer to reload data catalogs (or use target='master').",
                        },
                        status=400,
                    )
                    return
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/admin/give-item":
                target_mode = str(body.get("target", "player")).strip().lower()
                player = str(body.get("player", "")).strip().replace(" ", "_")
                raw_grade = str(body.get("grade", "normal")).strip().lower()
                allowed_grades = {"normal", "low", "high", "master", "perfect"}
                if raw_grade not in allowed_grades:
                    self._send_json({"ok": False, "error": f"Invalid grade '{raw_grade}'"}, status=400)
                    return
                raw_element = str(body.get("element", "none")).strip().lower()
                allowed_elements = {"none", "fire", "water", "wind", "earth", "ground"}
                if raw_element not in allowed_elements:
                    self._send_json({"ok": False, "error": f"Invalid element '{raw_element}'"}, status=400)
                    return
                no_warranty = 1 if body.get("no_warranty") else 0
                try:
                    item_unique = int(body.get("item_unique") or 0)
                    qty = max(1, min(1000, int(body.get("qty") or 1)))
                    raw_elem_lvl = int(body.get("element_level") or 0)
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "Item ID, quantity, and element rank must be integers"}, status=400)
                    return
                if raw_elem_lvl < 0 or raw_elem_lvl > 10:
                    self._send_json({"ok": False, "error": "element_level must be between 0 and 10"}, status=400)
                    return
                if item_unique <= 0:
                    self._send_json({"ok": False, "error": "Select a valid item"}, status=400)
                    return
                item_meta = ctx.game_data.items.get_item(item_unique)
                item_name = item_meta["name"] if item_meta else f"Item #{item_unique}"
                effective_grade = raw_grade if (item_meta and item_meta.get("supports_rarity")) else "normal"
                supports_elem = bool(item_meta and item_meta.get("element_slot") in ("weapon", "armor"))
                effective_element = raw_element if (supports_elem and raw_elem_lvl > 0) else "none"
                effective_elem_lvl = raw_elem_lvl if (supports_elem and effective_element != "none") else 0
                # Real GM orders (GMInfo.dat), all by item NAME or ItemUnique:
                #   /giveitemone <item_name> <qty> <char_name> <msg>  -> that one player
                #   /ciall       <item_name> <qty>                    -> all online
                # The earlier "/giveitem <player> <id> <qty> <grade> ..." and
                # "/giveitemall <id> ..." were not those signatures: /giveitem is
                # <minlevel> <maxlevel> <item_name> <qty> <msg>, so its _stscanf("%s %d
                # %d %s %d %s") failed on the name and it never delivered the item.
                if target_mode not in ("player", "all"):
                    self._send_json({"ok": False, "error": "target must be 'player' or 'all'"}, status=400)
                    return
                # The server resolves an item name or a numeric id, so pass the ID it knows.
                gm_item = str(item_unique)
                if target_mode == "all":
                    cmd = f"/ciall {gm_item} {qty}"
                else:
                    if not player:
                        self._send_json({"ok": False, "error": "Target character name required"}, status=400)
                        return
                    cmd = f"/giveitemone {gm_item} {qty} {player} Luminary"
                ok, msg = ctx.master.send_gm_order(cmd)
                self._send_json(
                    {
                        "ok": ok,
                        "message": msg,
                        "command": cmd,
                        "item_name": item_name,
                        "grade": effective_grade,
                        "no_warranty": bool(no_warranty),
                        "element": effective_element,
                        "element_level": effective_elem_lvl,
                        "note": "Server grants the base item; no GM order sets grade, element "
                                "or warranty, so those fields are recorded only.",
                    },
                    status=200 if ok else 400,
                )
                return

            if path == "/api/admin/wipe-inventory":
                raw_name = str(body.get("player", "")).strip()
                scope = str(body.get("scope", "inv")).strip().lower()
                if not raw_name:
                    self._send_json({"ok": False, "error": "Character name is required"}, status=400)
                    return
                if scope not in ("inv", "all"):
                    self._send_json({"ok": False, "error": "scope must be 'inv' or 'all'"}, status=400)
                    return
                live = read_live_telemetry() or {}
                online_names = {str(p.get("name", "")).lower() for p in (live.get("players") or [])}
                # The only inventory GM order on this server is /clearinv, which clears the
                # *issuing* GM's own inventory and takes no target or scope. The old call sent
                # "/wipeinv <name> <scope>", which is not a registered order, so the online
                # branch always failed. The DB path works for online and offline characters.
                res = ctx.db.wipe_character_inventory(raw_name, scope=scope)
                if res.get("ok"):
                    mode = "online_db" if raw_name.lower() in online_names else "offline_db"
                    ctx.logs.append(
                        "Manager",
                        f"Wiped DB inventory ({scope}) for character '{raw_name}' "
                        f"({res.get('cleared_slots', 0)} slots, {mode})",
                        source="manager",
                    )
                    res["mode"] = mode
                    res["message"] = f"Cleared {res.get('cleared_slots', 0)} slots for character '{raw_name}'"
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/admin/gm-mode":
                # /gmmode parses only a mode number and always reads serverid, so it can
                # only ever change the GM mode of the character that issues it. The old
                # call sent "/gmmode <name> <flag>", which is not that signature.
                #
                # /god and /onekill DO take a charunique, but charunique is a live
                # session index that is not stored in the database, so a name cannot be
                # resolved to it. The UI says the change lands on the issuing character.
                if not bool(body.get("enabled", True)):
                    ok, msg = ctx.master.send_gm_order("/gmmode 0")
                    target = "the character that issued the order"
                else:
                    level = body.get("level", 1)
                    try:
                        level = int(level)
                    except (TypeError, ValueError):
                        self._send_json({"ok": False, "error": "level must be an integer"}, status=400)
                        return
                    if level not in (1, 2):
                        self._send_json({"ok": False, "error": "level must be 1 (GM banner) or 2"}, status=400)
                        return
                    ok, msg = ctx.master.send_gm_order(f"/gmmode {level}")
                    target = "the character that issued the order"
                if ok:
                    ctx.logs.append("Manager", f"GM Mode change sent for {target}", source="manager")
                self._send_json(
                    {
                        "ok": ok,
                        "target": target,
                        "message": msg,
                        "note": "GM Mode applies to the character that issues the order; "
                                "the same order as typing /gmmode in game.",
                    },
                    status=200 if ok else 400,
                )
                return

            if path == "/api/admin/restore-organs":
                raw_name = str(body.get("player", "")).strip()
                if not raw_name:
                    self._send_json({"ok": False, "error": "Character name is required"}, status=400)
                    return
                live = read_live_telemetry() or {}
                online_names = {str(p.get("name", "")).lower() for p in (live.get("players") or [])}
                if raw_name.lower() in online_names:
                    tok = raw_name.replace(" ", "_")
                    ok, msg = ctx.master.send_gm_order(f"/restoreorgans {tok}")
                    if ok:
                        ctx.logs.append("Manager", f"Restored organs to max + hunger 0 for online character '{raw_name}'", source="manager")
                    self._send_json({"ok": ok, "mode": "online", "player": raw_name, "message": msg}, status=200 if ok else 400)
                    return
                res = ctx.db.restore_character_organs(raw_name)
                if res.get("ok"):
                    ctx.logs.append(
                        "Manager",
                        f"Restored DB organs to {res.get('max_organ')} and hunger=0 for offline character '{raw_name}'",
                        source="manager",
                    )
                    res["mode"] = "offline_db"
                    res["message"] = f"Restored organs (max {res.get('max_organ')}) & hunger=0 for offline character '{raw_name}'"
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/admin/quest/complete-step":
                raw_name = str(body.get("player", "")).strip()
                if not raw_name:
                    self._send_json({"ok": False, "error": "Target character name required"}, status=400)
                    return
                try:
                    quest_type = int(body.get("quest_type", -1))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "quest_type must be an integer"}, status=400)
                    return
                tok = raw_name.replace(" ", "_")
                # /questskip is not a GM order on this server; the real one is
                # /questclear <char_slot> <quest_type>, which only acts on the issuing GM.
                # There is no per-target quest GM order, so report that accurately.
                self._send_json(
                    {
                        "ok": False,
                        "error": "No per-character quest GM order exists on this server "
                                 "(in-game /questclear only affects the issuing GM)",
                    },
                    status=400,
                )
                return

            if path == "/api/npc-shops/update":
                npc_kind = str(body.get("npc_kind", "")).strip()
                items = body.get("items", [])
                try:
                    res = ctx.game_data.shops.update_shop(npc_kind, items)
                except ValueError as exc:
                    self._send_json({"ok": False, "error": str(exc)}, status=400)
                    return
                except Exception as exc:
                    self._send_json({"ok": False, "error": str(exc)}, status=500)
                    return
                # There is no /reload GM order on this server (no GMInfo.dat row and no
                # dispatcher branch), so vendor shops are re-sent from NPCSellList.txt on
                # the next client login. Report that instead of a fake "live reload".
                ctx.logs.append(
                    "Manager",
                    f"Updated NPC shop {npc_kind} ({res['item_count']} items; "
                    f"pushed to clients + patch_files, applies on next login)",
                    source="manager",
                )
                self._send_json({**res, "reloaded": True,
                                 "reload_message": "Applied on next client login (no live /reload order)"})
                return

            if path == "/api/towns/open":
                try:
                    vu = int(body.get("village_unique", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "village_unique must be an integer"}, status=400)
                    return
                enabled = bool(body.get("enabled", True))
                res = ctx.db.set_town_general_meeting(vu, enabled)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                # The real GM order is /cityhallon|/cityhalloff <village_id>; there is no
                # /townopen, and /cityhallon takes a single town id (0 is not "all towns").
                if vu == 0:
                    live_ok, live_msg = True, "All towns updated in DB (apply live per town via /cityhallon <id>)"
                else:
                    live_ok, live_msg = ctx.master.send_gm_order(f"/cityhall{'on' if enabled else 'off'} {vu}")
                ctx.logs.append(
                    "Manager",
                    f"Town General Meeting {'OPENED' if enabled else 'CLOSED'} for {'all towns (2..42)' if vu == 0 else f'town #{vu}'} (live={'OK' if live_ok else live_msg})",
                    source="manager",
                )
                self._send_json({**res, "live_sync": live_ok, "live_message": live_msg})
                return

            if path == "/api/towns/funds":
                try:
                    vu = int(body.get("village_unique", 0))
                    amount = int(body.get("amount", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "village_unique and amount must be integers"}, status=400)
                    return
                if not (1 <= vu <= 42) or amount == 0:
                    self._send_json({"ok": False, "error": "village_unique (1..42) and non-zero amount required"}, status=400)
                    return
                # /townfunds is not a GM order. The real order is
                # /addvillagescore <village_id> <score_delta>, which adds *village score*
                # (not City Hall gold). There is no GM order that moves treasury gold.
                self._send_json(
                    {
                        "ok": False,
                        "error": "No GM order moves City Hall treasury gold. "
                                 "In-game /addvillagescore <village_id> <score> changes village score only.",
                    },
                    status=400,
                )
                return

            if path == "/api/towns/stock-offer":
                try:
                    vu = int(body.get("village_unique", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "village_unique must be an integer"}, status=400)
                    return
                if not (1 <= vu <= 42):
                    self._send_json({"ok": False, "error": "village_unique must be 1..42"}, status=400)
                    return
                action = str(body.get("action", "start")).strip().lower()
                if action == "start":
                    try:
                        total_off = int(body.get("total_offering", 50000))
                        per_person = int(body.get("per_person", 5000))
                        price = int(body.get("price", 5000))
                    except (TypeError, ValueError):
                        self._send_json({"ok": False, "error": "total_offering, per_person, and price must be integers"}, status=400)
                        return
                    if total_off <= 0 or per_person <= 0 or price <= 0:
                        self._send_json({"ok": False, "error": "Offering quantities and price must be > 0"}, status=400)
                        return
                    cmd = f"/stockoffer {vu} {total_off} {per_person} {price}"
                elif action == "end":
                    cmd = f"/stockofferend {vu}"
                elif action == "lottery":
                    cmd = f"/stocklottery {vu}"
                else:
                    self._send_json({"ok": False, "error": "action must be start, end, or lottery"}, status=400)
                    return
                ok, msg = ctx.master.send_gm_order(cmd)
                if ok:
                    ctx.logs.append("Manager", f"Stock IPO '{action}' dispatched for town #{vu}", source="manager")
                self._send_json({"ok": ok, "message": msg}, status=200 if ok else 400)
                return

            if path == "/api/towns/give-stock":
                player = str(body.get("player", "")).strip()
                try:
                    vu = int(body.get("village_unique", 0))
                    amount = int(body.get("amount", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "village_unique and amount must be integers"}, status=400)
                    return
                res = ctx.db.give_town_stock(player, vu, amount)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                # /syncstock is not a GM order. /refreshstock re-reads market state from
                # the DB on the server side and takes no arguments.
                # /syncstock is not a GM order. /refreshstock re-reads market state from
                # the DB on the server side and takes no arguments.
                live_ok, live_msg = ctx.master.send_gm_order("/refreshstock")
                ctx.logs.append(
                    "Manager",
                    f"Adjusted town #{vu} shares for '{res['player']}' by {amount:+,} (now {res['new_amount']}, town total={res['total_stock']}, live={'OK' if live_ok else live_msg})",
                    source="manager",
                )
                self._send_json({**res, "live_sync": live_ok, "live_message": live_msg})
                return

            if path == "/api/towns/set-rank":
                player = str(body.get("player", "")).strip()
                try:
                    vu = int(body.get("village_unique", 0))
                    rank_type = int(body.get("rank_type", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "village_unique and rank_type must be integers"}, status=400)
                    return
                res = ctx.db.set_town_rank(vu, rank_type, player)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                # /syncrank is not a GM order. /refreshinvest re-reads town investor
                # info from the DB on the server side and takes no arguments.
                live_ok, live_msg = ctx.master.send_gm_order("/refreshinvest")
                action_desc = f"Assigned '{res['player']}'" if res["new_person_id"] > 0 else "Vacated"
                ctx.logs.append(
                    "Manager",
                    f"{action_desc} as {res['rank_name']} in town #{vu} (live={'OK' if live_ok else live_msg})",
                    source="manager",
                )
                self._send_json({**res, "live_sync": live_ok, "live_message": live_msg})
                return

            if path == "/api/events/dormancy":
                enabled = bool(body.get("enabled", False))
                start_date = str(body.get("start_date", "2026-01-01")).strip()
                end_date = str(body.get("end_date", "2099-12-31")).strip()
                if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", start_date) or not re.fullmatch(r"\d{4}-\d{2}-\d{2}", end_date):
                    self._send_json({"ok": False, "error": "Dates must be YYYY-MM-DD"}, status=400)
                    return
                if start_date > end_date:
                    self._send_json({"ok": False, "error": "start_date cannot be after end_date"}, status=400)
                    return
                try:
                    offline_days = int(body.get("offline_days", 30))
                    duration_days = int(body.get("duration_days", 30))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "offline_days and duration_days must be integers"}, status=400)
                    return
                res = ctx.db.save_dormancy_config(enabled, start_date, end_date, offline_days, duration_days)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                _write_dormancy_config_ini(res["config"])
                # The server has no /dormancy GM order (its GMInfo.dat registers only
                # setdormancyaccount), so the old live-sync call always failed. The event
                # window is driven by tbl_DormancyConfig + DormancyConfig.ini, which we just
                # wrote, so the change is live for the next login without a GM order.
                ctx.logs.append(
                    "Manager",
                    f"Dormancy Event {'ENABLED' if enabled else 'DISABLED'} ({start_date} .. {end_date}, offline={res['config']['offline_days']}d, duration={res['config']['duration_days']}d)",
                    source="manager",
                )
                res["live_sync"] = True
                res["live_message"] = "Applied via tbl_DormancyConfig + DormancyConfig.ini (no GM order needed)"
                res["items"] = list(DORMANCY_CATALOG)
                self._send_json(res)
                return

            if path == "/api/events/dormancy/account":
                account_id = str(body.get("account_id", "")).strip()
                char_name = str(body.get("char_name", "")).strip()  # accepted for API compatibility
                state_raw = body.get("dormancy_state")
                dormancy_state = None if state_raw is None else bool(state_raw)
                try:
                    points_delta = int(body.get("points_delta", 0) or 0)
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "points_delta must be an integer"}, status=400)
                    return
                res = ctx.db.set_account_dormancy(account_id, dormancy_state, points_delta)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                # /dormancyset and /dormancypoints are not GM orders on this server
                # (GMInfo.dat has no such rows), so those live-sync calls were dead.
                # The DB row is authoritative and is re-read on next login.
                live_msgs: list[str] = []
                ctx.logs.append(
                    "Manager",
                    f"Updated Dormancy account '{account_id}' (state={res['dormancy_state']}, pts={res['dormancy_points']})",
                    source="manager",
                )
                res["live_messages"] = live_msgs
                self._send_json(res)
                return

            if path == "/api/manager/restart":
                ctx.logs.append("Manager", "Server Manager restart requested from UI", source="manager")
                self._send_json({"ok": True, "message": "Restarting Server Manager..."})
                ctx.schedule_self_restart()
                return

            if path == "/api/admin/gm-command":
                cmd = str(body.get("command", "")).strip()
                if not cmd.startswith("/"):
                    self._send_json({"ok": False, "error": "Commands must start with /"}, status=400)
                    return
                ok, msg = ctx.master.send_gm_order(cmd)
                self._send_json({"ok": ok, "message": msg})
                return

            if path == "/api/visibility/items/toggle":
                try:
                    uid = int(body.get("item_unique", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "item_unique must be an integer"}, status=400)
                    return
                hidden = bool(body.get("hidden", True))
                res = ctx.content.set_item_hidden(uid, hidden)
                if res.get("ok"):
                    ctx.game_data.items.ensure_loaded(force=True)
                    rebuild_manifest()
                    ctx.logs.append("Manager", f"Item #{uid} ({res.get('name', '')}) visibility set to {'HIDDEN' if hidden else 'VISIBLE'}", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/visibility/mobs/toggle":
                kind_type = str(body.get("kind_type", "")).strip()
                if not kind_type:
                    self._send_json({"ok": False, "error": "kind_type is required"}, status=400)
                    return
                hidden = bool(body.get("hidden", True))
                res = ctx.content.set_mob_hidden(kind_type, hidden)
                if res.get("ok"):
                    rebuild_manifest()
                    ctx.logs.append("Manager", f"Mob {kind_type} ({res.get('name', '')}) visibility set to {'HIDDEN' if hidden else 'VISIBLE'}", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/visibility/hunting-grounds/toggle":
                try:
                    midx = int(body.get("map_index", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "map_index must be an integer"}, status=400)
                    return
                hidden = bool(body.get("hidden", True))
                res = ctx.content.set_hunting_ground_hidden(midx, hidden)
                if res.get("ok"):
                    rebuild_manifest()
                    ctx.logs.append("Manager", f"Hunting ground #{midx} ({res.get('name', '')}) set to {'HIDDEN' if hidden else 'VISIBLE'}", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/map-editor/launch":
                map_file = str(body.get("map_file", "")).strip()
                res = ctx.map_editor.launch(map_file)
                if res.get("ok"):
                    ctx.logs.append("Manager", res["message"], source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/map-editor/stop":
                res = ctx.map_editor.stop()
                if res.get("ok"):
                    ctx.logs.append("Manager", res["message"], source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/map-editor/sync":
                direction = str(body.get("direction", "client_to_server")).strip()
                res = ctx.map_editor.sync_maps(direction=direction)
                if res.get("ok"):
                    manifest = rebuild_manifest()
                    res["patch_file_count"] = manifest.get("file_count", 0)
                    ctx.logs.append("Manager", f"Synced .map files ({direction}): staged={res.get('staged_patch_files', 0)}", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/map-editor/map/update":
                try:
                    midx = int(body.get("map_index", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "map_index must be an integer"}, status=400)
                    return
                res = ctx.map_editor.update_map_info(midx, body)
                if res.get("ok"):
                    rebuild_manifest()
                    ctx.logs.append("Manager", f"Updated mapinfoE.txt settings for MapIndex {midx}", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/map-editor/map/clone":
                try:
                    src_idx = int(body.get("source_map_index", -1))
                    new_idx = int(body.get("new_map_index", 0))
                    min_lv = int(body.get("min_level", 0) or 0)
                    max_lv = int(body.get("max_level", 0) or 0)
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "Map indices and levels must be integers"}, status=400)
                    return
                res = ctx.map_editor.clone_map(
                    source_map_index=src_idx,
                    new_map_index=new_idx,
                    new_name=str(body.get("new_name", "")),
                    folder_name=str(body.get("folder_name", "")),
                    min_level=min_lv,
                    max_level=max_lv,
                    hidden_by_default=bool(body.get("hidden_by_default", True)),
                )
                if res.get("ok"):
                    rebuild_manifest()
                    ctx.logs.append("Manager", f"Cloned map {src_idx} -> #{new_idx} ({res.get('map_file')})", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/map-editor/gates/save":
                res = ctx.map_editor.save_gate(body)
                if res.get("ok"):
                    rebuild_manifest()
                    ctx.logs.append("Manager", f"Saved Gate #{res.get('unique')} in GateInfoE.txt", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/map-editor/gates/delete":
                try:
                    uniq = int(body.get("unique", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "unique must be an integer"}, status=400)
                    return
                res = ctx.map_editor.delete_gate(uniq)
                if res.get("ok"):
                    rebuild_manifest()
                    ctx.logs.append("Manager", f"Deleted Gate #{uniq} from GateInfoE.txt", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/db/accounts":
                res = ctx.db.create_account(
                    account_id=str(body.get("account_id", "")),
                    password=str(body.get("password", "")),
                    gm_level=int(body.get("gm_level", 0)),
                )
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/db/accounts/update":
                res = ctx.db.update_account(
                    account_id=str(body.get("account_id", "")),
                    gm_level=body.get("gm_level"),
                    banned=body.get("banned"),
                    password=body.get("password"),
                )
                if res.get("ok") and body.get("password") is not None:
                    ctx.logs.append("Manager", f"Password updated for account '{str(body.get('account_id', '')).strip()}'", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/db/accounts/reset-password":
                acct = str(body.get("account_id", "")).strip()
                res = ctx.db.reset_password(account_id=acct, new_password=str(body.get("password", "")))
                if res.get("ok"):
                    ctx.logs.append("Manager", f"Password reset for account '{acct}'", source="manager")
                self._send_json(res, status=200 if res.get("ok") else 400)
                return

            if path == "/api/config/manager":
                saved = save_manager_config(body)
                self._send_json({"ok": True, "manager": saved})
                return

            if path == "/api/config/sync-ip":
                try:
                    res = sync_ip_and_paths(
                        public_ip=str(body.get("public_ip", "127.0.0.1")),
                        private_ip=body.get("private_ip"),
                        db_ip=body.get("db_ip"),
                    )
                    ctx.logs.append("Manager", f"Synced cluster IPs -> {res['public_ip']} (DB={res['db_ip']})", source="manager")
                    self._send_json({"ok": True, "result": res})
                except Exception as exc:
                    self._send_json({"ok": False, "error": str(exc)}, status=400)
                return

            if path == "/api/config/file":
                key = str(body.get("key", ""))
                content = str(body.get("content", ""))
                try:
                    fpath = write_config_file(key, content)
                    ctx.logs.append("Manager", f"Saved config file: {key} ({fpath})", source="manager")
                    self._send_json({"ok": True, "path": fpath})
                except Exception as exc:
                    self._send_json({"ok": False, "error": str(exc)}, status=400)
                return

            if path == "/api/admin/add-skill-exp":
                cname = str(body.get("char_name", "")).strip()
                try:
                    skill_u = int(body.get("skill_unique", 0))
                    amount = int(body.get("amount", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "skill_unique and amount must be integers"}, status=400)
                    return
                if not cname:
                    self._send_json({"ok": False, "error": "char_name is required"}, status=400)
                    return
                if skill_u < 1 or skill_u > 255:
                    self._send_json({"ok": False, "error": "skill_unique must be 1..255"}, status=400)
                    return
                if amount <= 0:
                    self._send_json({"ok": False, "error": "amount must be > 0"}, status=400)
                    return
                # /addskillexp is not a GM order. The real one, /incskillexp, applies
                # only to the issuing GM's own characters by slot, so there is no
                # per-target live path. The DB path below covers online and offline.
                skill_meta = ctx.game_data.skills.get(skill_u) or {}
                skill_name = skill_meta.get("name", f"Skill #{skill_u}")
                db_res = ctx.db.add_character_skill_exp(cname, skill_u, amount)
                if not db_res.get("ok"):
                    self._send_json(db_res, status=400)
                    return
                ctx.logs.append(
                    "Manager",
                    f"Offline DB added {amount} EXP to {cname}'s {skill_name} (#{skill_u}) -> {db_res['new_exp']}",
                    source="manager",
                )
                self._send_json(
                    {
                        **db_res,
                        "mode": "offline_db",
                        "skill_name": skill_name,
                        "message": f"Added {amount:,} EXP to offline character {cname}'s {skill_name} (EXP {db_res['old_exp']:,} -> {db_res['new_exp']:,}; applies on next login).",
                    }
                )
                return

            if path == "/api/boxes/save":
                try:
                    box_u = int(body.get("box_unique", 0))
                    box_type = int(body.get("box_type", 1))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "box_unique and box_type must be integers"}, status=400)
                    return
                entries = body.get("entries")
                if not isinstance(entries, list):
                    self._send_json({"ok": False, "error": "entries must be a list"}, status=400)
                    return
                res = ctx.boxes.save_box_table(box_u, entries, box_type=box_type)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                if res.get("box_info_updated"):
                    rebuild_manifest()
                # /reloadboxes is not a GM order; box drop tables are read at
                # boot and re-sent to clients, so they apply on the next login.
                reloaded, reload_msg = (True, "Applied on next GameServer restart / client login")
                ctx.logs.append("Manager", f"Saved box #{box_u} drop table ({res['entry_count']} entries, live_reload={reloaded})", source="manager")
                self._send_json({**res, "reloaded": reloaded, "reload_message": reload_msg})
                return

            if path == "/api/boxes/delete":
                try:
                    box_u = int(body.get("box_unique", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "box_unique must be an integer"}, status=400)
                    return
                res = ctx.boxes.delete_box_table(box_u)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                # /reloadboxes is not a GM order; box drop tables are read at
                # boot and re-sent to clients, so they apply on the next login.
                reloaded, reload_msg = (True, "Applied on next GameServer restart / client login")
                ctx.logs.append("Manager", f"Deleted custom box #{box_u} drop table (live_reload={reloaded})", source="manager")
                self._send_json({**res, "reloaded": reloaded, "reload_message": reload_msg})
                return

            if path == "/api/boxes/select/save":
                try:
                    box_u = int(body.get("box_unique", 0))
                    item1 = int(body.get("item1", 0))
                    item2 = int(body.get("item2", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "box_unique, item1, and item2 must be integers"}, status=400)
                    return
                res = ctx.boxes.save_select_box(box_u, item1, item2)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                rebuild_manifest()
                # /reloadboxes is not a GM order; box drop tables are read at
                # boot and re-sent to clients, so they apply on the next login.
                reloaded, reload_msg = (True, "Applied on next GameServer restart / client login")
                ctx.logs.append("Manager", f"Saved SelectBox #{box_u} ({item1}, {item2}, live_reload={reloaded})", source="manager")
                self._send_json({**res, "reloaded": reloaded, "reload_message": reload_msg})
                return

            if path == "/api/item-editor/save":
                try:
                    uid = int(body.get("unique", 0))
                except (TypeError, ValueError):
                    self._send_json({"ok": False, "error": "unique must be an integer"}, status=400)
                    return
                fn = str(body.get("file", "")).strip()
                updates = body.get("updates")
                if not isinstance(updates, list):
                    self._send_json({"ok": False, "error": "updates must be a list"}, status=400)
                    return
                res = ctx.item_editor.save_item(uid, fn, updates)
                if not res.get("ok"):
                    self._send_json(res, status=400)
                    return
                rebuild_manifest()
                ctx.logs.append("Manager", f"Updated item #{uid} in {fn} & rebuilt patch manifest", source="manager")
                self._send_json(res)
                return

            if path == "/api/patch/rebuild":
                m = rebuild_manifest()
                ctx.logs.append(
                    "Manager",
                    f"Rebuilt client patch manifest ({m.get('file_count', 0)} files, {m.get('total_bytes', 0)} bytes)",
                    source="manager",
                )
                self._send_json(
                    {
                        "ok": True,
                        "version": m.get("version"),
                        "generated_at": m.get("generated_at"),
                        "updated_at": m.get("generated_at"),
                        "file_count": m.get("file_count", 0),
                        "total_bytes": m.get("total_bytes", 0),
                    }
                )
                return

            self._send_json({"ok": False, "error": f"Not found: {path}"}, status=404)

        def _handle_sse(self) -> None:
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-cache")
            self.send_header("Connection", "keep-alive")
            self.end_headers()

            sub = ctx.logs.subscribe()
            last_status = 0.0
            try:
                while True:
                    now = time.monotonic()
                    if now - last_status >= 1.5:
                        snap = f"event: status\ndata: {json.dumps(ctx.build_status())}\n\n".encode("utf-8")
                        self.wfile.write(snap)
                        self.wfile.flush()
                        last_status = now
                    try:
                        msg = sub.get(timeout=0.3)
                        self.wfile.write(msg.encode("utf-8"))
                        self.wfile.flush()
                    except queue.Empty:
                        continue
            except (BrokenPipeError, ConnectionResetError, OSError):
                pass
            finally:
                ctx.logs.unsubscribe(sub)

        def _serve_static(self, req_path: str) -> None:
            rel = "index.html" if req_path in ("/", "") else req_path.lstrip("/")
            candidate = (STATIC_DIR / rel).resolve()
            if not str(candidate).startswith(str(STATIC_DIR.resolve())) or not candidate.is_file():
                self.send_error(HTTPStatus.NOT_FOUND, "Not found")
                return
            mime, _ = mimetypes.guess_type(str(candidate))
            raw = candidate.read_bytes()
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Type", f"{mime or 'application/octet-stream'}; charset=utf-8")
            self.send_header("Content-Length", str(len(raw)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(raw)

    return Handler


class QuietThreadingHTTPServer(ThreadingHTTPServer):
    """ThreadingHTTPServer that suppresses expected client keep-alive socket resets."""

    allow_reuse_address = False

    def server_bind(self) -> None:
        if os.name == "nt" and hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()

    def handle_error(self, request: Any, client_address: Any) -> None:
        exc = sys.exc_info()[1]
        if isinstance(exc, (ConnectionResetError, BrokenPipeError, ConnectionAbortedError)):
            return
        super().handle_error(request, client_address)


def create_server(host: str = "127.0.0.1", port: int = 9090, ctx: ManagerContext | None = None) -> tuple[ThreadingHTTPServer, ManagerContext]:
    """Instantiate the ThreadingHTTPServer and its shared ManagerContext."""
    shared = ctx or ManagerContext()
    httpd = QuietThreadingHTTPServer((host, port), make_handler(shared))
    shared.attach_httpd(httpd)
    return httpd, shared
