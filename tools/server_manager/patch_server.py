"""SHA-256 manifest builder and safe patch file server for Luminary V2."""

from __future__ import annotations

from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import time
from typing import Any

from .config import REPO_ROOT


PATCH_DIR = REPO_ROOT / "patch_files"
MANIFEST_PATH = PATCH_DIR / "manifest.json"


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
        if p.resolve() == MANIFEST_PATH.resolve():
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

    manifest = {
        "version": int(time.time()),
        "generated_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "file_count": len(files),
        "total_bytes": total_bytes,
        "files": files,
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
