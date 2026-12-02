## Summary
<!-- Describe what this pull request changes and why. -->

## Type of Change
- [ ] Bug fix
- [ ] Feature
- [ ] Server Manager (`tools/server_manager/`)
- [ ] Build or Documentation

## Testing & Verification
<!-- List the build targets, unit tests, or runtime checks you ran to verify your changes. -->

## Checklist
- [ ] Legacy C++ files (`src/GoonZuWorld/`, `src/DBManager/`) preserve **CP949 + CRLF** encoding
- [ ] If shared headers/structs (`CommonHeader.h`, `cltItem.h`, `NPC.h`, `MapTypeManager.h`, `MsgType*.h`) changed, all matching binaries (`GameDBManager`, `GameServer`, `Client`) were rebuilt
- [ ] No machine-specific runtime files (`runtime/MasterServer/serverinfo.txt`, `runtime/AuthServer/`, `tools/server_manager/visibility_state.json`, logs, crash dumps, compiled `.exe`/`.pdb`, or copyrighted client assets) are included
- [ ] Relevant tests (`python -m unittest tools/server_manager/tests/test_manager.py`) or build checks (`scripts/build.ps1`) pass
