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

## Repository & Coding Rules

- **Legacy C++ Encoding:** Source files under `src/GoonZuWorld/` and `src/DBManager/` use **CP949 + CRLF** line endings. Preserve CP949 encoding and CRLF line endings when editing legacy C++ files so Korean comments and string tables are not corrupted.
- **No Unrelated Runtime / Asset Files:** Never commit:
  - Machine-specific configs such as `runtime/MasterServer/serverinfo.txt`
  - Compiled binaries or symbols (`.exe`, `.dll`, `.pdb`)
  - Runtime logs or crash dumps (`runtime/logs/`, `CrashDumps/`, `GMCommand*.txt`)
  - Copyrighted Luminary client assets
- **Verification:**
  - If you modify C++ sources, verify compilation using `.\scripts\build.ps1` (e.g., `.\scripts\build.ps1 -Only GameServer -Fast` or `-Only All`).
  - If you modify Server Manager files (`tools/server_manager/`), run:
    ```powershell
    python -m unittest tools/server_manager/tests/test_manager.py
    ```
