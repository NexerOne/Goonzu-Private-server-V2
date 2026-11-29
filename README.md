# Luminary: Rise of the GoonZu — Private Server V2

A modernized **Luminary: Rise of the GoonZu (Global / English)** private server stack, standalone client build, auto-patching Win32 launcher, SQL Server provisioning suite, and web-based **Unified Server Manager**.

For full installation, compilation, database provisioning, LAN configuration, and troubleshooting instructions, see the **[Step-by-Step Setup & Reproduction Guide](docs/SETUP_GUIDE.md)**.

---

## Key Achievements & Implemented Features

### Build System & Toolchain Modernization
- **Visual Studio 2022 (`v143` / Win32):** Migrated `src/GoonZuServer.sln` (6 static libraries + 8 server executables) and added standalone projects for `GoonZuWorld_Client.vcxproj` and `LuminaryLauncher.vcxproj`.
- **Fast Parallel & Unity Builds:** Enabled `PreferredToolArchitecture=x64` (`Hostx64`), VS 2022 Unity (`Jumbo`) builds, multi-processor MSBuild (`/m`), and [`scripts/build.ps1`](scripts/build.ps1) with targeted `-Only` and `-Fast` incremental build flags.
- **Clean English/Global Baseline:** Stripped unused publisher/anti-cheat SDKs and non-English compile-time branches from `GoonZuWorld`.

### Server Stability, Performance & Diagnostics
- **Headless 8-Service Cluster:** Eliminated blocking `MessageBox` dialogs (including ODBC errors and `KingGuri` / `SantaRaccoon` startup popups) so all 8 services run unattended.
- **Unified Crash Diagnostics:** Integrated a MiniDump + PDB symbol stack-trace crash handler across all 8 servers (`runtime/<Service>/CrashDumps/`).
- **Networking & Memory Fixes:** Fixed x86 session OOM limits, eliminated 100 KB per-send stack allocations, disabled Nagle/20 ms send stalls, removed startup log/cross-thread `SendMessage` bottlenecks, and enabled automatic world unblocking (`maintenance_state: 0`).
- **Live Telemetry:** `GameServer` writes real-time metrics (FPS, DB latency, DB init completion, maintenance state, active events, Black Army timer, online player list) to `runtime/GameServer/Config/LiveTelemetry.json`.

### Standalone Client & Auto-Patcher
- **Standalone English Client:** Built `Goonzu_Client.exe` without Steam or Valofe launcher gates, expanded `NTextManager` (2 MB buffer / 32k hash slots), expanded `MAX_ITEM_IMAGE_NUM` (`6000` with bounds checks), and added Release `MsgBoxError.log` logging.
- **Win32 Launcher (`LuminaryLauncher.exe`):** Self-contained WinHTTP + BCrypt SHA-256 + NCR-encrypted `ServerIP.dat` updater that syncs files from the LAN patch server, updates `fullscreen.txt`, and launches `Goonzu_Client.exe`.
- **LAN Patch Server (`0.0.0.0:8080`):** Built into Server Manager (`patch_files/manifest.json`), supporting SHA-256 verification and `delete_files` manifest cleanup of legacy Valofe/Steam leftovers (`Goonzu.exe`, `GoonzuLuminary.url`, `steam_api.dll`, `steam_appid.txt`, `sdkencryptedappticket.dll`).

### Unified Server Manager (`http://127.0.0.1:9090`)
- **Zero External Python Dependencies:** Pure Python 3 standard library backend (`tools/server_manager/`) and dark-mode web UI, launchable via [`ServerManager.bat`](ServerManager.bat).
- **Cluster & Log Management:** Start, stop, restart, or gracefully restart all 8 services in dependency order with real-time aggregated log viewing and download.
- **Database & Account Tools:** SQL Server Express health checks, character/account browser, account status toggling, and account password reset (`/api/db/accounts/reset-password`).
- **Live GM & Content Administration:**
  - Verified **GM Command Console** catalog backed by MasterServer protocol (`GMOrder`).
  - **3x/day Event Scheduler** (`tools/server_manager/event_schedule.json`) for **Dark Army**, **Bonus Hunting EXP**, and **Bonus Manufacture EXP** with manual trigger controls.
  - **Item Giver** (`/giveitem`) supporting item rarity grades (`Low`, `Normal`, `Master`, `Perfect`), element enchant ranking (`1–10`), warranty-period removal, and translated English item names (`TextMgr_Item_ENG.ntx`).
  - **NPC Shop Manager** to add/remove sold items on NPCs (e.g., Angelet, Clara, Reco).
  - **Character Inventory Wipe** (`/wipeinv`) and **Quest Step Skip with Reward Granting** (`/questskip`).

### Gameplay & Content Fixes
- Fixed **client level-up crash** caused by unmapped Steam quest types.
- Expanded item icon tables (`ITEMIMG01..20`), raised `MAX_MAP_NUMBER` (`500`), `MAX_MAPTYPE_NUMBER` (`300`), `MAX_NPC_GROUP_NUMBER` (`2000`), and `MAX_TRANSFORM_CHAR` (`80`), and added `NULL` map guards in `cltNPCManagerServer::SetChar`.
- Hid internal GM `[type][unique]` suffixes from player quest dialogue.
- Fixed **Ankaran** beginner town auto-accept and **Bank** account opening / durability sync.
- Implemented **Box opening** (`BoxItemMgr` loading `Data/BoxUnique.txt` and `Data/GachaBox.txt`), all **70 spirits/transforms**, missing **rings/avatar rings** (`AvilityType`), **Chocolate Egg** 3x drop rate + 23 `HEALEFT_*` buff handlers, missing hunting-ground mobs (such as Foggy Labyrinth 3F *The Dark Priest*), and 29 `ATTACKTYPE_*` / 15 `BULLETKIND_*` definitions.
- Fixed bonus EXP / Manufacture EXP announcement formatting and disabled the irrelevant **Koinobory** event on Global.

---

## Architecture & Default Ports

| Service / Component | Role | Default Ports | Location |
|---|---|---|---|
| **Unified Server Manager** | Web dashboard, SQL admin, event scheduler, MasterServer GM client | `127.0.0.1:9090` | [`tools/server_manager/`](tools/server_manager/) |
| **LAN Patch Server** | HTTP client updater (`manifest.json` + payload files) | `0.0.0.0:8080` | [`tools/server_manager/patch_server.py`](tools/server_manager/patch_server.py) |
| **ServerAgent** | Local IPC router between MasterServer and services | `6400`, `6500` | `runtime/ServerAgent/` |
| **MasterServer** | Cluster coordinator, heartbeats, GM gateway | `8200` | `runtime/MasterServer/` |
| **LogDBManager** | `GameLog` SQL persistence worker | `8300` | `runtime/LogDBManager/` |
| **AccountDBManager** | `GZAccountDB` login/account broker | `9100`, `10001` | `runtime/AccountDBManager/` |
| **GameDBManager** | `GoonzuSpecial01` character/world DB broker | `9001` | `runtime/GameDBManager/` |
| **AuthServer** | Front/Game player authentication broker | `5600`, `8700` | `runtime/AuthServer/` |
| **FrontServer** | Public client login gateway & world list | `5200`, `5700` | `runtime/FrontServer/` |
| **GameServer** | Primary Luminary world simulation server | `4010` | `runtime/GameServer/` |

---

## Repository Structure

```text
├── db/
│   └── setup/                  # Deduplicated SQL Server schema & seed scripts (01..05)
├── docs/
│   └── SETUP_GUIDE.md          # Complete step-by-step installation & reproduction guide
├── scripts/
│   ├── build.ps1               # Targeted/parallel MSBuild script (Release/Debug Win32)
│   ├── setup_db.ps1            # Automated SQL Server Express DB provisioning script
│   └── sync_gameserver_assets.ps1  # Links client assets into runtime/GameServer
├── runtime/                    # Service working directories, configs & built EXEs (git-ignored)
├── src/
│   ├── GoonZuServer.sln        # Main Visual Studio 2022 solution (libs + 8 server projects)
│   ├── GoonZuWorld/            # Shared game logic, GameServer & standalone Client projects
│   ├── DBManager/              # AccountDBManager, GameDBManager_World, LogDBManager
│   ├── Server/                 # AuthServer, FrontServer
│   ├── AdminSystem/            # MasterServer, ServerAgent
│   └── Tools/LuminaryLauncher/ # Standalone Win32 auto-patching client launcher
├── tools/
│   └── server_manager/         # Python 3 Unified Server Manager web app & unit tests
└── ServerManager.bat           # One-click headless launcher + Edge app UI opener
```

---

## Quick Start

> Full prerequisites, troubleshooting, and client distribution details are in **[`docs/SETUP_GUIDE.md`](docs/SETUP_GUIDE.md)**.

```powershell
# 1. Provision SQL Server Express databases (Mixed Mode Auth must be enabled)
.\scripts\setup_db.ps1 -ServerInstance ".\SQLEXPRESS"

# 2. Build all 8 servers, standalone client, and Win32 launcher (Release|Win32)
.\scripts\build.ps1 -Only All

# 3. Link base Luminary English client assets into runtime\GameServer
.\scripts\sync_gameserver_assets.ps1 -ClientDir "C:\Path\To\Luminary_Client_Assets"

# 4. Launch the Unified Server Manager (opens http://127.0.0.1:9090 & starts patch server on :8080)
.\ServerManager.bat
```

In the Server Manager UI:
1. Open **Config & Network**, set your **Public IP** (`127.0.0.1` for local play or your LAN IP e.g. `192.168.1.x` for LAN clients), **Private IP** (`127.0.0.1`), and **DB IP** (`.\SQLEXPRESS`), then click **Sync IPs & Paths**.
2. Click **Start Cluster** on the **Dashboard** and wait until all **8/8** services show `RUNNING`.
3. Configure `launcher.ini` in your client folder (`ServerIP` and `PatchURL`) and run `LuminaryLauncher.exe`. Default seeded test accounts: `admin` / `admin123` (GM level 120) and `player1` / `player123`.

---

## Contributor Notes

- **Legacy C++ Encoding:** Source files under `src/GoonZuWorld/` and `src/DBManager/` use **CP949 + CRLF** line endings. Preserve CP949 encoding and CRLF when modifying legacy C++ files to avoid corrupting Korean comments or string tables.
- **Machine-Specific Runtime Files:** Do not commit local edits to `runtime/MasterServer/serverinfo.txt`, `runtime/AuthServer/`, `runtime/logs/`, or runtime `GMCommand*.txt` logs.
