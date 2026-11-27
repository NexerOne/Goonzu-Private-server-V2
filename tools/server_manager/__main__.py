"""CLI entrypoint for the Luminary V2 Unified Server Manager."""

from __future__ import annotations

import argparse
from pathlib import Path
import shutil
import subprocess
import webbrowser

from .config import load_manager_config
from .server import create_server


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
    cfg = load_manager_config()
    parser = argparse.ArgumentParser(description="Luminary: Rise of the GoonZu V2 Unified Server Manager")
    parser.add_argument("--host", default=cfg.get("host", "127.0.0.1"))
    parser.add_argument("--port", type=int, default=int(cfg.get("port", 9090)))
    parser.add_argument("--open", action="store_true", help="Launch browser / Edge app window automatically")
    args = parser.parse_args()

    httpd, ctx = create_server(args.host, args.port)
    url = f"http://{args.host}:{args.port}"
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
