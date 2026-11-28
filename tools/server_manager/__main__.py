"""CLI entrypoint for the Luminary V2 Unified Server Manager."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import webbrowser

from .config import load_manager_config
from .server import create_server


def _ensure_stdio() -> None:
    """Redirect None stdout/stderr when launched headlessly under pythonw.exe."""
    if sys.stdout is None:
        sys.stdout = open(os.devnull, "w", encoding="utf-8")
    if sys.stderr is None:
        sys.stderr = open(os.devnull, "w", encoding="utf-8")


def open_dashboard(url: str) -> None:
    """Open the dashboard in Edge --app mode if available, falling back to default browser."""
    edge_candidates = [
        Path(r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"),
        Path(r"C:\Program Files\Microsoft\Edge\Application\msedge.exe"),
    ]
    edge = next((p for p in edge_candidates if p.exists()), None)
    if edge is None:
        found = shutil.which("msedge")
        if found:
            edge = Path(found)
    if edge is not None:
        try:
            subprocess.Popen([str(edge), f"--app={url}"])
            return
        except OSError:
            pass
    webbrowser.open(url)


def main() -> None:
    _ensure_stdio()
    cfg = load_manager_config()
    parser = argparse.ArgumentParser(description="Luminary: Rise of the GoonZu V2 Unified Server Manager")
    parser.add_argument("--host", default=cfg.get("host", "127.0.0.1"))
    parser.add_argument("--port", type=int, default=int(cfg.get("port", 9090)))
    parser.add_argument("--open", action="store_true", help="Launch browser / Edge app window automatically")
    args = parser.parse_args()

    httpd = None
    ctx = None
    for attempt in range(25):
        try:
            httpd, ctx = create_server(args.host, args.port)
            break
        except OSError:
            if attempt == 24:
                raise
            time.sleep(0.25)
    assert httpd is not None and ctx is not None
    ctx.start_patch_server()
    open_host = "127.0.0.1" if args.host == "0.0.0.0" else args.host
    url = f"http://{open_host}:{args.port}"
    print(f"Unified Server Manager listening on {url}")
    if args.open:
        open_dashboard(url)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        ctx.close()
        httpd.server_close()


if __name__ == "__main__":
    main()
