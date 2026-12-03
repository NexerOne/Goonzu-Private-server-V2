# Luminary: Rise of the GoonZu — Private Server V2

A modernized **Luminary: Rise of the GoonZu (Global / English)** private server stack, standalone client build, auto-patching Win32 launcher, SQL Server provisioning suite, and web-based **Unified Server Manager**.

For full installation, compilation, database provisioning, LAN configuration, and troubleshooting instructions, see the **[Step-by-Step Setup & Reproduction Guide](docs/SETUP_GUIDE.md)**. For a source-level map of every module and protocol in `src/`, see the **[Feature Map](docs/FEATURE_MAP.md)**.

---

## Key Achievements & Implemented Features

### Build System & Toolchain Modernization
- **Visual Studio 2022 (`v143`, Hybrid x64 / Win32):** Migrated `src/GoonZuServer.sln` to build the unified server (`Goonzu_Server.exe` + `GameDBCore.lib`) in native **`Release|x64`**, while keeping `GoonZuWorld_Client.vcxproj` and `LuminaryLauncher.vcxproj` in **`Release|Win32`**.
- **Consolidated Source Layout:** Reorganized `src/` from 21 scattered directories into 3 top-level folders (`GoonZuWorld/`, `Libs/`, `Launcher/`), with all server logic unified under `src/GoonZuWorld/Server/` (`Unified/`, `GameDBCore/`, `Protocols/`).
- **Fast Parallel & Unity Builds:** Enabled `PreferredToolArchitecture=x64` (`Hostx64`), VS 2022 Unity (`Jumbo`) builds, multi-processor MSBuild (`/m`), and [`scripts/build.ps1`](scripts/build.ps1) with targeted `-Only` and `-Fast` incremental build flags.
- **Clean English/Global Baseline:** Stripped unused publisher/anti-cheat SDKs and non-English compile-time branches from `GoonZuWorld`.

### Unified Single-Process Server, Security & Performance
- **Unified Native x64 Architecture (8 -> 1 Process):** Absorbed the legacy standalone daemons (`FrontServer`, `AuthServer`, `AccountDBManager`, `GameDBManager`, `LogDBManager`, `MasterServer`, `ServerAgent`) directly into `Goonzu_Server.exe` via `Unified::FrontGateway` (`:5700`), `AuthService` + `AccountDBPool`, `AdminHttpServer` (`127.0.0.1:9095` bearer-token HTTP API), and in-process `GameDBCore.lib` (`InProcessDBBus`).
- **Forward-Secret Wire Encryption (ECDH P-256 + AES-256-GCM):** Replaced the legacy rolling XOR cipher in `ITZEncrypt` (`src/Libs/ITZNetLib/`) with Windows CNG ephemeral **ECDH P-256 + HKDF-SHA256 + AES-256-GCM** on both Front (`:5700`) and Game (`:4010`) links, dropping unencrypted or replayed/tampered packets.
- **PBKDF2-HMAC-SHA256 Account Hashing & Rate Limiting:** Replaced plaintext `tbl_Account.UserPW` storage and authentication with Windows CNG / Python **PBKDF2-HMAC-SHA256** (`100,000` iterations, 16-byte CSPRNG salt, constant-time verify, transparent lazy upgrade on login) plus per-IP and per-account login failure rate limiting.
- **Headless Operation & Crash Diagnostics:** Eliminated blocking `MessageBox` dialogs (including ODBC errors and `KingGuri` / `SantaRaccoon` startup popups) and integrated a MiniDump + PDB symbol stack-trace crash handler (`runtime/GameServer/CrashDumps/`).
- **Networking & Memory Fixes:** Fixed session OOM limits, eliminated 100 KB per-send stack allocations, disabled Nagle/20 ms send stalls, removed startup log/cross-thread `SendMessage` bottlenecks, and enabled automatic world unblocking (`maintenance_state: 0`).
- **Live Telemetry:** `Goonzu_Server.exe` writes real-time metrics (FPS, DB latency, DB init completion, maintenance state, active events, Black Army timer, online player list) to `runtime/GameServer/Config/LiveTelemetry.json`.
- **Security & Crash Hardening:** Bound internal/admin ports to localhost, blocked unauthenticated/RCE admin vectors, fixed `RichODBC` `SQLGetDiagRec` loops & retry freezes, unsigned hash indexing & CP949 `IsCorrectID`, packet/opcode/format-string/auth guards, pre-ingame opcode allowlist & `MAKENEWCHAR` validation, zombie-sprite/order/animation bounds, and chat spam/mute/DBCS/`ChatEdit`/`AbuseFilter` hardening.
- **Phase 1 Codebase Cleanup & Hardening (`refactor/deepseek-cleanup`):** Removed 160 verified dead source files (~34.7k lines of superseded pre-NInterface/legacy dialogs & stubs) plus unused `Client/Rain`, `Client/PCRoom`, and `Feast-Chief3.cpp`; added `pclMapManager`/`pclCurrentMap` and `CR[1]` null guards, fixed a null-then-deref in `ServerAction`, bounded item/house/ASI IP copies (`StringCchCopy`/`_snprintf_s`), and replaced 61 runtime format-string `sprintf` calls in `Server-BonusTime.cpp` (see [`docs/REFACTOR_AUDIT.md`](docs/REFACTOR_AUDIT.md) and [`docs/REFACTOR_CHANGELOG.md`](docs/REFACTOR_CHANGELOG.md)).

### Standalone Client, 2D Map Editor & Auto-Patcher
- **Standalone English Client:** Built `Goonzu_Client.exe` without Steam or Valofe launcher gates, expanded `NTextManager` (2 MB buffer / 32k hash slots), expanded `MAX_ITEM_IMAGE_NUM` (`6000` with bounds checks), and added Release `MsgBoxError.log` logging.
- **Built-in 2D Map Editor (`cltMapEdit`):** Launchable via `Goonzu_Client.exe -mapedit [MapFilePath]` (defaults to `MainMap.map`) or directly from Server Manager alongside a live client, with guarded `InitBrush()` (no missing-brush popups) and clean tile rendering.
- **Win32 Launcher (`LuminaryLauncher.exe`):** Self-contained WinHTTP + BCrypt SHA-256 + NCR-encrypted `ServerIP.dat` updater that syncs files from the LAN patch server, updates `fullscreen.txt`, and launches `Goonzu_Client.exe`.
- **LAN Patch Server (`0.0.0.0:8080`):** Built into Server Manager (`patch_files/manifest.json`), supporting SHA-256 verification and `delete_files` manifest cleanup of legacy Valofe/Steam leftovers (`Goonzu.exe`, `GoonzuLuminary.url`, `steam_api.dll`, `steam_appid.txt`, `sdkencryptedappticket.dll`).

### Unified Server Manager (`http://127.0.0.1:9090`)
- **Zero External Python Dependencies:** Pure Python 3 standard library backend (`tools/server_manager/`) with single-instance `SO_EXCLUSIVEADDRUSE` port binding and dark-mode **10-tab** web UI, launchable via [`ServerManager.bat`](ServerManager.bat).
- **Dashboard & Services/Logs:** Start, stop, or gracefully restart the unified `GameServer` (`1/1`) via bearer-authenticated HTTP Admin API (`127.0.0.1:9095`, `AdminApiClient`), with real-time log viewing, download, and online player kick/ban.
- **Events & Schedule (incl. Dormancy Event):**
  - **3x/day Event Scheduler** (`tools/server_manager/event_schedule.json`) for **Dark Army**, **Bonus Hunting EXP**, and **Bonus Manufacture EXP** with manual trigger controls.
  - **Dormancy Event (Returning Players):** Toggle, date window, 22-item catalog, and per-account Dormancy point/status management (`tbl_DormancyConfig`, `tbl_DormancyAccount`, `DormancyConfig.ini`, `/dormancy`, `/dormancyset`, `/dormancypoints`).
- **Admin & GM + NPC Shops:**
  - **52 verified GM commands** in the GM Command Console (`tools/server_manager/gm_catalog.py`) backed by MasterServer protocol (`GMOrder`).
  - **GM Mode Toggle** (`/gm`, `/gmmode` — GM banner, God Mode, 1-Hit Kill) and **Organ & Satiety Restore** (`/restoreorgans`, `/organs`, with offline DB fallback).
  - **Item Giver** (`/giveitem`) supporting item rarity grades (`Low`, `Normal`, `Master`, `Perfect`), element enchant ranking (`1–10`), warranty-period removal, and translated English item names (`TextMgr_Item_ENG.ntx`).
  - **Character Inventory Wipe** (`/wipeinv`), **Quest Step Skip with Reward Granting** (`/questskip`), and **NPC Shop Manager** to add/remove sold items on NPCs.
- **Towns & Ranks:** Inspect and open all 42 towns, fund treasuries, manage stock IPOs and share adjustments (`tbl_StockItem`/`tbl_CityHall`), and assign/vacate all 16 `RANKTYPE_*` governance positions (`/townopen`, `/townfunds`, `/stockoffer`, `/stockofferend`, `/stocklottery`, `/syncstock`, `/syncrank`).
- **Content Visibility (`tools/server_manager/content_manager.py`):** Pre-release hide/unhide toggles for **Items**, **Mobs**, and **Hunting Grounds / Dungeons** with automatic `.orig.bak` backups, `visibility_state.json` persistence, and LAN patch sync.
- **Map Editor (`tools/server_manager/content_manager.py`):** Native 2D Tile & Collision Editor (`cltMapEdit`) launcher/sync, binary `.map` header reader, `mapinfoE.txt` settings editor, `GateInfoE.txt` portal/entrance CRUD, and 1-click dungeon map cloning.
- **Database & Accounts + Config & Network:** SQL Server Express health checks, PBKDF2-SHA256 account creation/password reset (`/api/db/accounts/reset-password`) & `migrate_plaintext_passwords()`, character/account browser, account status toggling, `UnifiedServer.json` editor, IP sync, and LAN patch manifest rebuild.

### Gameplay & Content Fixes
- **Level-Up & Horse Market Stability:** Fixed client level-up crash from unmapped Steam quest types and fixed the Horse Market crash in `cltHorseManager::GetText` (mismatched printf args vs Steam `.ntx` strings) with UI/order bounds guards.
- **Fishing & Dark Army (`BlackWar`) Fixes:** Pre-validates skill and catchable fish before consuming worms (`Char-Item.cpp`), fixes 1-based list index, Gold Rod (`17160`), `clTempItem.Init()`, and `ServerDB-Fishing.cpp` durability bounds; raises `MAX_CHAR_NUMBER` (`24000`) / `MAX_NPC_NUMBER` (`15000`), caps Dark Army spawns at `MAX_NPC_NUMBER - 500`, and fixes `BlackWarInfo.txt` 6-column saving.
- **Steam Collection & Title System:** Full Collection & Title pipeline (`tbl_PersonCollection` / `tbl_PersonCollectionTitle`, NCR `CollectionInfo`/`ItemInfo`/`TitleInfo` loader, inventory/pet/mount/soulguard/transform registration, `ParametaBox` stat/Luk/atk/def bonuses, overhead title rendering, `/collection` (`/col`) & `/title` dialogs, **Menu -> Community -> Collection** dropdown entry, and polished Steam UI).
- **World Limits, Localization & Item Systems:** Expanded item icon tables (`ITEMIMG01..20`), raised `MAX_MAP_NUMBER` (`500`), `MAX_MAPTYPE_NUMBER` (`300`), `MAX_NPC_GROUP_NUMBER` (`2000`), and `MAX_TRANSFORM_CHAR` (`80`), added `NULL` map guards in `cltNPCManagerServer::SetChar`, translated remaining Korean map names/gate descriptions (`Data/mapinfoE.txt`, `GateInfoE.txt`), and resolved `NoName` village/hunt/reserved map entries.
- **Towns, Economy & Content:** Hid internal GM `[type][unique]` suffixes from player quest dialogue, fixed **Ankaran** beginner town auto-accept and **Bank** account opening/durability sync, implemented **Box opening** (`BoxItemMgr` with `Data/BoxUnique.txt` and `Data/GachaBox.txt`), all **70 spirits/transforms**, missing **rings/avatar rings** (`AvilityType`), **Chocolate Egg** 3x drop rate + 23 `HEALEFT_*` buff handlers, missing hunting-ground mobs, 29 `ATTACKTYPE_*` / 15 `BULLETKIND_*` definitions, bonus EXP formatting, and disabled the irrelevant **Koinobory** event on Global.

---

## Architecture & Default Ports

| Service / Component | Role | Default Ports | Location |
|---|---|---|---|
| **Unified Server Manager** | Web dashboard, SQL admin, event scheduler, content/map tools | `127.0.0.1:9090` | [`tools/server_manager/`](tools/server_manager/) |
| **LAN Patch Server** | HTTP client updater (`manifest.json` + payload files) | `0.0.0.0:8080` | [`tools/server_manager/patch_server.py`](tools/server_manager/patch_server.py) |
| **Luminary Unified Server (`Goonzu_Server.exe` x64)** | All-in-one server: `FrontGateway` (ECDH/AES-GCM), `AuthService` + `AccountDBPool`, in-process `GameDBCore` (`InProcessDBBus`), `GameWorld`, & bearer-auth `AdminHttpServer` | `5700` (Front), `4010` (Game), `127.0.0.1:9095` (Admin API) | `runtime/GameServer/` |

---

## Repository Structure

```text
├── db/
│   └── setup/                  # Deduplicated SQL Server schema & seed scripts (01..05)
├── docs/
│   ├── SETUP_GUIDE.md          # Complete step-by-step installation & reproduction guide
│   ├── FEATURE_MAP.md          # Source-level lookup index of every feature area in src/
│   ├── REFACTOR_AUDIT.md       # Phase 1 refactor audit report
│   └── REFACTOR_CHANGELOG.md   # Review ledger for dead-code cleanup & safety fixes
├── scripts/
│   ├── build.ps1               # Targeted/parallel MSBuild script (x64 Server + Win32 Client/Launcher)
│   ├── setup_db.ps1            # Automated SQL Server Express DB provisioning script
│   ├── migrate_password_hashing.sql # Widens UserPW & creates PBKDF2-SHA256 auth procedures
│   └── sync_gameserver_assets.ps1   # Links client assets into runtime/GameServer
├── runtime/                    # Unified GameServer/Client working dirs & configs (git-ignored)
├── src/
│   ├── GoonZuServer.sln        # Visual Studio 2022 solution (shared libs + x64 GameServer)
│   ├── GoonZuWorld/            # Unified Server (`Server/Unified/`, `Server/GameDBCore/`, `Server/Protocols/`), shared logic & Client (`Release|Win32`)
│   ├── Libs/                   # Shared libraries (`Common/`, `ITZNetLib/`, `NLib/`, `NStatistics/`, `RichODBC/`, `Unzip/`)
│   └── Launcher/               # Standalone Win32 auto-patching client launcher (`LuminaryLauncher.vcxproj`)
├── tools/
│   └── server_manager/         # Python 3 Unified Server Manager web app & unit tests
├── CONTRIBUTING.md             # PR workflow, encoding rules & verification steps
└── ServerManager.bat           # One-click headless launcher + Edge app UI opener
```

---

## Quick Start

> Full prerequisites, troubleshooting, and client distribution details are in **[`docs/SETUP_GUIDE.md`](docs/SETUP_GUIDE.md)**.

```powershell
# 1. Provision SQL Server Express databases & PBKDF2 auth SPs (Mixed Mode Auth must be enabled)
.\scripts\setup_db.ps1 -ServerInstance ".\SQLEXPRESS"

# 2. Build x64 Unified Server (GameDBCore + Goonzu_Server.exe), Win32 Client, and Win32 Launcher
.\scripts\build.ps1 -Only All

# 3. Link base Luminary English client assets into runtime\GameServer
.\scripts\sync_gameserver_assets.ps1 -ClientDir "C:\Path\To\Luminary_Client_Assets"

# 4. Launch the Unified Server Manager (opens http://127.0.0.1:9090 & starts patch server on :8080)
.\ServerManager.bat
```

In the Server Manager UI:
1. Open **Config & Network**, set your **Public IP** (`127.0.0.1` for local play or your LAN IP e.g. `192.168.1.x` for LAN clients), **Private IP** (`127.0.0.1`), and **DB IP** (`.\SQLEXPRESS`), then click **Sync IPs & Paths**.
2. Click **Start Cluster** on the **Dashboard** and wait until the unified `GameServer` (`1/1`) shows `RUNNING`.
3. Configure `launcher.ini` in your client folder (`ServerIP` and `PatchURL`) and run `LuminaryLauncher.exe`. Default seeded test accounts: `admin` / `admin123` (GM level 120) and `player1` / `player123` (hashed with PBKDF2-HMAC-SHA256).

---

## Contributor Notes

- **Contribution Guide & Codebase Map:** See [`CONTRIBUTING.md`](CONTRIBUTING.md) for PR rules and [`docs/FEATURE_MAP.md`](docs/FEATURE_MAP.md) to locate subsystems quickly.
- **Legacy C++ Encoding:** Source files under `src/GoonZuWorld/` and `src/Libs/` use **CP949 + CRLF** line endings. Preserve CP949 encoding and CRLF when modifying legacy C++ files to avoid corrupting Korean comments or string tables.
- **Shared Header / ABI Rule:** Modifying shared headers (`CommonHeader.h`, `cltItem.h`, `NPC.h`, `MapTypeManager.h`, `MsgType*.h`, `FrontMsg.h`) affects struct layouts across binaries—rebuild matching consumers (`GameDBCore`, `GameServer`, `Client`) and distribute the new `Goonzu_Client.exe` via `patch_files/`.
- **Machine-Specific Runtime Files:** Do not commit local edits to `runtime/GameServer/Config/UnifiedServer.json`, `runtime/logs/`, `runtime/**/CrashDumps/`, `runtime/GameServer/GMCommand*.txt`, or `tools/server_manager/visibility_state.json`.
