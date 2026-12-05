"""SHA-256 manifest builder and safe patch file server for Luminary V2."""

from __future__ import annotations

from datetime import datetime, timezone
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import socket
import sys
import time
from typing import Any
from urllib.parse import unquote, urlparse

from .config import REPO_ROOT


PATCH_DIR = REPO_ROOT / "patch_files"
MANIFEST_PATH = PATCH_DIR / "manifest.json"
DELETE_FILES_CONFIG = PATCH_DIR / "delete_files.json"
DEFAULT_DELETE_FILES: list[str] = [
    "Goonzu.exe",
    "GoonzuLuminary.url",
    "steam_api.dll",
    "steam_appid.txt",
    "sdkencryptedappticket.dll",
]


def _is_safe_delete_relpath(rel_path: str) -> bool:
    s = rel_path.strip().replace("\\", "/")
    if not s or s.startswith("/") or ":" in s or ".." in s:
        return False
    if s.lower() in ("luminarylauncher.exe", "goonzu_client.exe", "launcher.ini"):
        return False
    return True


def get_delete_files() -> list[str]:
    """Return obsolete client files that launchers should remove during patching."""
    if DELETE_FILES_CONFIG.is_file():
        try:
            raw = json.loads(DELETE_FILES_CONFIG.read_text(encoding="utf-8"))
            if isinstance(raw, list):
                return [str(x).strip().replace("\\", "/") for x in raw if _is_safe_delete_relpath(str(x))]
        except Exception:
            pass
    return list(DEFAULT_DELETE_FILES)


def _sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(1024 * 256)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def ensure_patch_dir() -> None:
    PATCH_DIR.mkdir(parents=True, exist_ok=True)


def rebuild_manifest() -> dict[str, Any]:
    """Scan patch_files/ recursively, hash files with SHA-256, and write manifest.json."""
    ensure_patch_dir()
    files: list[dict[str, Any]] = []
    total_bytes = 0

    for p in sorted(PATCH_DIR.rglob("*")):
        if not p.is_file():
            continue
        if p.resolve() in (MANIFEST_PATH.resolve(), DELETE_FILES_CONFIG.resolve()):
            continue
        # Never ship editor backups or in-progress temp files to players.
        # content_manager.py writes "<file>.orig.bak" next to every data file it
        # rewrites (so the first write is reversible) and "<file>.tmp" while
        # writing. Neither is game data: shipping them wastes the player's
        # bandwidth and fills the client folder with .bak clutter.
        if p.name.endswith((".orig.bak", ".bak", ".tmp")):
            continue
        rel = p.relative_to(PATCH_DIR).as_posix()
        size = p.stat().st_size
        total_bytes += size
        files.append(
            {
                "path": rel,
                "size": size,
                "sha256": _sha256_file(p),
            }
        )

    delete_files = get_delete_files()
    manifest = {
        "version": int(time.time()),
        "generated_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "file_count": len(files),
        "total_bytes": total_bytes,
        "files": files,
        "delete_count": len(delete_files),
        "delete_files": delete_files,
    }
    MANIFEST_PATH.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


def get_manifest() -> dict[str, Any]:
    """Return cached manifest.json or rebuild if missing/invalid."""
    ensure_patch_dir()
    if MANIFEST_PATH.exists():
        try:
            data = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
            if isinstance(data, dict) and isinstance(data.get("files"), list):
                return data
        except Exception:
            pass
    return rebuild_manifest()


def resolve_patch_file(rel_path: str) -> Path | None:
    """Safely resolve a relative path under patch_files/, preventing directory traversal."""
    ensure_patch_dir()
    cleaned = rel_path.lstrip("/").replace("\\", "/")
    if not cleaned or cleaned == "manifest.json":
        return None
    candidate = (PATCH_DIR / cleaned).resolve()
    root_resolved = PATCH_DIR.resolve()
    try:
        candidate.relative_to(root_resolved)
    except ValueError:
        return None
    return candidate if candidate.is_file() else None


def get_primary_lan_ip() -> str:
    """Return the host's primary non-loopback LAN IPv4 address (fallback 127.0.0.1)."""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("8.8.8.8", 80))
            ip = s.getsockname()[0]
            if ip and not ip.startswith("127."):
                return ip
    except OSError:
        pass
    try:
        for info in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            ip = info[4][0]
            if ip and not ip.startswith("127.") and not ip.startswith("169.254."):
                return ip
    except OSError:
        pass
    return "127.0.0.1"


class QuietPatchHTTPServer(ThreadingHTTPServer):
    """Dedicated LAN HTTP patch server suppressing benign client keep-alive resets."""

    allow_reuse_address = True

    def handle_error(self, request: Any, client_address: Any) -> None:
        exc = sys.exc_info()[1]
        if isinstance(exc, (ConnectionResetError, BrokenPipeError, ConnectionAbortedError)):
            return
        super().handle_error(request, client_address)


def create_patch_http_server(host: str = "0.0.0.0", port: int = 8080) -> QuietPatchHTTPServer:
    """Instantiate the read-only client patch HTTP server."""

    class PatchHandler(BaseHTTPRequestHandler):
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

        def do_GET(self) -> None:  # noqa: N802
            path = urlparse(self.path).path
            if path in ("/manifest.json", "/patch/manifest.json"):
                self._send_json(get_manifest())
                return

            rel: str | None = None
            if path.startswith("/patch/files/"):
                rel = unquote(path[len("/patch/files/") :])
            elif path.startswith("/files/"):
                rel = unquote(path[len("/files/") :])

            if rel is not None:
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

            self._send_json({"ok": False, "error": f"Not found: {path}"}, status=404)

    return QuietPatchHTTPServer((host, port), PatchHandler)
