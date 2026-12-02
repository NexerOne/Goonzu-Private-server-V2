# Contributing to Luminary: Rise of the GoonZu — Private Server V2

Thank you for your interest in contributing!

## How Changes Are Accepted

- Direct pushes to `main` are not permitted for external contributors.
- All changes must be submitted via a **Fork -> Feature Branch -> Pull Request** targeting `main`.
- Every pull request requires explicit review and approval from the repository owner (`@NexerOne`, enforced via [`.github/CODEOWNERS`](.github/CODEOWNERS)) before it can be merged.

## Workflow

1. Fork this repository on GitHub and create a dedicated feature or fix branch from `main`.
2. Make focused, well-tested changes.
3. Open a Pull Request targeting `main` and fill out all sections of the PR template.

## Codebase Navigation & Docs

- [`docs/SETUP_GUIDE.md`](docs/SETUP_GUIDE.md) — Full environment setup, build targets, DB provisioning, and troubleshooting
- [`docs/FEATURE_MAP.md`](docs/FEATURE_MAP.md) — Fast lookup index of every feature area, message type, and catalog under `src/`
- [`docs/REFACTOR_AUDIT.md`](docs/REFACTOR_AUDIT.md) & [`docs/REFACTOR_CHANGELOG.md`](docs/REFACTOR_CHANGELOG.md) — Phase 1 dead-code cleanup & safety hardening records

## Repository & Coding Rules

- **Legacy C++ Encoding:** Source files under `src/GoonZuWorld/` and `src/DBManager/` use **CP949 + CRLF** line endings. Preserve CP949 encoding and CRLF line endings when editing legacy C++ files so Korean comments and string tables are not corrupted.
- **Shared Header / ABI Rule:** Modifying shared headers (`CommonHeader.h`, `cltItem.h`, `NPC.h`, `MapTypeManager.h`, `MsgType*.h`) alters struct layouts across binaries. Always rebuild all matching consumers (`GameDBManager`, `GameServer`, `Client`) together and stage the updated `Goonzu_Client.exe` for patching.
- **No Unrelated Runtime / Asset Files:** Never commit:
  - Machine-specific configs such as `runtime/MasterServer/serverinfo.txt`
  - Local runtime state such as `runtime/AuthServer/` or `tools/server_manager/visibility_state.json`
  - Compiled binaries or symbols (`.exe`, `.dll`, `.pdb`)
  - Runtime logs or crash dumps (`runtime/logs/`, `runtime/**/CrashDumps/`, `runtime/MasterServer/GMCommand*.txt`)
  - Copyrighted Luminary client assets
- **Verification:**
  - If you modify C++ sources, verify compilation using `.\scripts\build.ps1` (e.g., `.\scripts\build.ps1 -Only GameServer -Fast` or `-Only All`).
  - If you modify Server Manager files (`tools/server_manager/`), keep dependencies pure Python 3 stdlib, bump `MANAGER_BUILD` in `tools/server_manager/server.py` for API/UI changes, restart with `.\ServerManager.bat --restart`, and run:
    ```powershell
    python -m unittest tools/server_manager/tests/test_manager.py
    ```
