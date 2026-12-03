# Step-by-Step Setup & Reproduction Guide

This guide walks through reproducing the **Luminary: Rise of the GoonZu — Private Server V2** environment from scratch: SQL Server database provisioning, Visual Studio 2022 compilation, game asset wiring, Unified Server Manager setup, LAN client patching, and verification.

Back to overview: [`README.md`](../README.md)

---

## 1. Requirements

### Operating System & Filesystem
- **Windows 10 / 11 (x64)** or **Windows Server 2019 / 2022**
- **NTFS** drive for the repository and game assets (required by `mklink /J` NTFS directory junctions in `scripts/sync_gameserver_assets.ps1`)
- PowerShell 5.1+

### Build Toolchain (for compiling C++ binaries)
1. **Visual Studio 2022 Build Tools** (or Visual Studio 2022 Community/Professional/Enterprise) with:
   - Workload: **Desktop development with C++**
   - Platform Toolset: **`v143`** (`x64` for `GameDBCore` and `Goonzu_Server.exe`; `Win32` for `Goonzu_Client.exe` and `LuminaryLauncher.exe`)
   - **Windows 10 / 11 SDK (`10.0`)**
   - > **Note:** `scripts/build.ps1` expects `MSBuild.exe` at:
     > `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe`
     > If you use VS Community/Professional/Enterprise instead of Build Tools, update `$msbuild` on line 15 of [`scripts/build.ps1`](../scripts/build.ps1).
2. **Microsoft DirectX SDK (June 2010)** installed at the default path:
   - `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\`
   - Required by `GoonZuWorld_Server.vcxproj` (`Lib\x64`) and `GoonZuWorld_Client.vcxproj` (`Lib\x86` for `ddraw`, `dsound`, `DxErr`, etc.).

### Database Engine
- **Microsoft SQL Server 2019 or 2022 Express** (default named instance `.\SQLEXPRESS`)
  - Must have **Mixed Mode Authentication** (SQL Server and Windows Authentication mode) enabled.
  - **`sqlcmd`** installed and available on `PATH` (used by `scripts/setup_db.ps1` and Server Manager's DB client).
  - **SQL Server ODBC driver** (present by default on Windows; used by `Goonzu_Server.exe` via `AccountDBPool` and in-process `GameDBCore.lib`).

### Runtime & Tooling
- **Python 3.10+** (64-bit Windows installer including `python.exe` and `pythonw.exe`).
  - Uses **Python standard library only** — **no `pip install` or virtual environment required**.
- **Git for Windows**
- **Base Luminary: Rise of the GoonZu (Global/English) Client Assets**
  - The repository contains source code, SQL scripts, and server/manager tooling, **not** copyrighted client assets (`char/`, `Map/`, `Tile/`, `Item/`, `Data/`, `TextMgr/`, `music/`, `Eft/`, `NInterface/`, `quest/`, audio DLLs, etc.).
  - You must supply an extracted English/Global Luminary client directory as the asset source.

---

## 2. Clone the Repository

```powershell
git clone https://github.com/NexerOne/Goonzu-Private-server-V2.git
cd "Goonzu-Private-server-V2"
```

---

## 3. Configure SQL Server & Provision Databases

### 3.1 Enable Mixed Mode Authentication
The server binaries and management UI connect using SQL login **`GZServer`**. Ensure your SQL Server Express instance allows SQL Server Authentication:

1. Connect via SSMS (or `sqlcmd -S .\SQLEXPRESS -E`) and enable **SQL Server and Windows Authentication mode** under *Server Properties -> Security*.
2. Restart the SQL Server service so Mixed Mode takes effect:

```powershell
Restart-Service "MSSQL`$SQLEXPRESS"
```

### 3.2 Run the Database Setup Script
Run [`scripts/setup_db.ps1`](../scripts/setup_db.ps1) from an elevated or Windows-Auth-privileged PowerShell prompt:

```powershell
.\scripts\setup_db.ps1 -ServerInstance ".\SQLEXPRESS"
```

This executes the 5 deduplicated scripts under `db/setup/` in order, followed by [`scripts/migrate_password_hashing.sql`](../scripts/migrate_password_hashing.sql) against `GZAccountDB`:
1. `01_create_login_and_dbs.sql` — Creates SQL login `GZServer` (password `um7aZd/`), creates `GZAccountDB`, `GoonzuSpecial01`, and `GameLog` using SQL Server's `InstanceDefaultDataPath` / `InstanceDefaultLogPath`, sets compatibility/ANSI flags, adds `[GZServer]` as `db_owner` on all 3 databases, and configures loopback linked servers.
2. `02_accountdb_schema.sql` — Provisions account tables, cross-DB procedures, Dormancy Event tables & stored procedures (`tbl_DormancyConfig`, `tbl_DormancyAccount`), and seeds default test accounts:
   - **`admin`** / **`admin123`** (`GameMasterLevel = 120`)
   - **`player1`** / **`player123`** (`GameMasterLevel = 0`)
3. `03_gamedb_schema.sql` — Provisions world tables, indexes, Steam Collection & Title tables & stored procedures (`tbl_PersonCollection`, `tbl_PersonCollectionTitle`), and world stored procedures in `GoonzuSpecial01`.
4. `04_gamedb_seed.sql` — Seeds initial game time and `tbl_System` baseline rows.
5. `05_logdb_schema.sql` — Provisions logging tables and `rsp_LogInsert` in `GameLog`.
6. `migrate_password_hashing.sql` — Widens `GZAccountDB.dbo.tbl_Account.UserPW` to `varchar(256)` and creates `rsp_AccountAuthFetch`, `rsp_AccountLoginSuccess`, and `rsp_ManagerAuthFetch` for Windows CNG **PBKDF2-HMAC-SHA256** verification (with transparent lazy upgrade on login; Server Manager's `DBClient.create_account`, `reset_password`, and `migrate_plaintext_passwords` also hash with `$pbkdf2-sha256$100000$`).

The script finishes by printing object counts for all 3 databases and verifying `GZServer` SQL login connectivity on each database. Expected healthy summary:
- `GZAccountDB`: **5** tables, **44** procedures (`OK: GZAccountDB GZServer`, including `rsp_AccountAuthFetch`, `rsp_AccountLoginSuccess`, and `rsp_ManagerAuthFetch`)
- `GoonzuSpecial01`: **204** tables, **816** procedures (`OK: GoonzuSpecial01 GZServer`)
- `GameLog`: **23** tables, **26** procedures (`OK: GameLog GZServer`)

> **Security Note:** If you expose this server beyond a private LAN/test machine, change the `GZServer` SQL password (in SQL Server, `runtime/GameServer/Config/UnifiedServer.json`, and `tools/server_manager/config.py`) and change the default `admin` / `player1` passwords via Server Manager or SQL. Client <-> server traffic on ports `5700` (Front) and `4010` (Game) enforces ephemeral **ECDH P-256 + HKDF-SHA256 + AES-256-GCM** wire encryption.

---

## 4. Build the Unified Server, Client & Launcher

Run the build script from the repository root:

```powershell
.\scripts\build.ps1 -Only All
```

This compiles **`GameDBCore`** + **`GoonZuWorld_Server`** in **`Release|x64`**, and **`GoonZuWorld_Client`** + **`LuminaryLauncher`** in **`Release|Win32`** using Unity builds, outputting executables directly into:
- `runtime/GameServer/Goonzu_Server.exe` (`x64` unified server: FrontGateway `:5700`, Auth+AccountDB, in-process `GameDBCore.lib`, World `:4010`, Admin HTTP `:9095`)
- `runtime/Client/Goonzu_Client.exe` (`Win32` client)
- `tools/launcher/LuminaryLauncher.exe` (`Win32` launcher)

### Targeted & Fast Rebuilds (During Development)
Once static libraries are built once, you can rebuild individual components in seconds/minutes instead of rebuilding the full solution:

```powershell
# Fast incremental Unified GameServer (x64 + GameDBCore.lib) rebuild
.\scripts\build.ps1 -Only GameServer -Fast

# Standalone English Client only (Win32)
.\scripts\build.ps1 -Only Client -Fast

# Win32 Launcher only
.\scripts\build.ps1 -Only Launcher

# Build entire solution without Unity batching or force clean rebuild
.\scripts\build.ps1 -Only All -NoUnity
.\scripts\build.ps1 -Only All -Rebuild
```

Valid `-Only` values: `All`, `Server`, `GameServer`, `GameDBCore`, `Client`, `Launcher`. Valid `-Configuration` values: `Release` (default), `Debug`.

> **Shared Headers & ABI Compatibility:** Modifying shared headers (`CommonHeader.h`, `cltItem.h`, `NPC.h`, `MapTypeManager.h`, `MsgType*.h`, `FrontMsg.h`) changes struct sizes/layouts across binaries. Always rebuild **both** `GameServer` (`-Only Server`) and `Client` (`-Only Client`) and push the new `Goonzu_Client.exe` via `patch_files/` + `LuminaryLauncher.exe`. Current raised engine limits: `MAX_CHAR_NUMBER=24000`, `MAX_NPC_NUMBER=15000`, `MAX_MAP_NUMBER=500`, `MAX_MAPTYPE_NUMBER=300`, `MAX_NPC_GROUP_NUMBER=2000`, `MAX_TRANSFORM_CHAR=80`, `MAX_ITEM_IMAGE_NUM=6000`.

---

## 5. Sync Game Assets into `runtime\GameServer`

`GameServer` reads maps, item definitions, quest files, monster/NPC data, text managers, and `.dat` configuration files from its working directory. Link your base English Luminary client assets into `runtime/GameServer/`:

```powershell
.\scripts\sync_gameserver_assets.ps1 -ClientDir "C:\Path\To\Base_Luminary_Client"
```

What this script does:
1. Creates NTFS directory junctions (`mklink /J`) for 35 read-only asset folders (`Activity`, `Data`, `HuntMapInfo`, `Item`, `Map`, `NPCGroup`, `quest`, `TextMgr`, `Tile`, etc.).
2. Copies `Config/` as an isolated writable folder (so `LiveTelemetry.json` and server logs stay separate from your client folder).
3. Copies required root files and DLLs (`Config.Dat`, `LevelUpExp.dat`, `LevelUpFame.dat`, `servicearea.txt`, `SkillLevelUpExp.dat`, `Version.dat`, `ijl15.dll`, `ogg.dll`, `OpenAL32.dll`, `vorbis.dll`, `vorbisfile.dll`).
4. Copies tracked `runtime/GameServer/gamemode_server.dat` to `runtime/GameServer/GameMode.dat` (ensuring `GameServer` boots in server mode rather than client mode).
5. Ensures `ServerData/`, `ServerData/KingGuri/KingGuriInfo.txt`, `ServerData/War/BlackWarInfo.txt`, and `Statistics/` exist.

> **Moving or Renaming Folders:** Because `sync_gameserver_assets.ps1` creates absolute NTFS directory junctions (`mklink /J`), if you ever move or rename your repository or client directory, re-run `.\scripts\sync_gameserver_assets.ps1 -ClientDir "<NewPath>"` and click **Sync IPs & Paths** in Server Manager.

> **Box Drop Tables & Content Backups:** If you maintain custom box drop definitions under `runtime/GameServer/ServerData/Box/<ItemUnique>.txt` or updated `Data/BoxUnique.txt`, `Data/GachaBox.txt`, and `TextMgr/TextMgr_Item_ENG.ntx`, make sure matching client-side `Data/` and `TextMgr/` files are present in your client folder (or staged in `patch_files/`). Server Manager's **Content Visibility** and **Map Editor** tabs automatically create `.orig.bak` backups under `Data/` before modifying `mapinfoE.txt`, `GateInfoE.txt`, `HuntMapInfo.txt`, etc., and can sync changes straight into `patch_files/`.

---

## 6. Start the Unified Server Manager & Configure Networking

### 6.1 Launch Server Manager
Double-click [`ServerManager.bat`](../ServerManager.bat) or run from PowerShell:

```powershell
python -m tools.server_manager --open
```

- Dashboard UI: **`http://127.0.0.1:9090`**
- LAN Client Patch Server: **`http://0.0.0.0:8080`** (starts automatically with Server Manager)
- Restart Server Manager after editing `tools/server_manager/`: run `.\ServerManager.bat --restart` (or `POST http://127.0.0.1:9090/api/manager/restart`).

### 6.2 Sync IPs & Executable Paths
1. Open the **Config & Network** tab in Server Manager.
2. Enter your network addresses and click **Sync IPs & Paths**:
   - **Localhost-only testing (client on the same PC):**
     - `Public IP`: `127.0.0.1`
     - `Private IP`: `127.0.0.1`
     - `DB IP`: `.\SQLEXPRESS`
   - **LAN / VM testing (clients on other PCs on your network):**
     - `Public IP`: your server host's LAN IPv4 address (e.g., `192.168.1.14`)
     - `Private IP`: `127.0.0.1`
     - `DB IP`: `.\SQLEXPRESS`

> **Keep `DB IP` as `.\SQLEXPRESS`:** Always leave `DB IP` set to `.\SQLEXPRESS` (not `127.0.0.1`) so `runtime/GameServer/Config/UnifiedServer.json` resolves your named SQL Express instance cleanly.

> **Why `PublicIP` matters:** `FrontGateway` inside `Goonzu_Server.exe` listens on port `5700`, returns the `public_ip` from `runtime/GameServer/Config/UnifiedServer.json` in the world list, and clients then connect directly to `public_ip:4010`. If `PublicIP` is `127.0.0.1`, remote LAN clients will try to connect to `127.0.0.1:4010` on their own machine and fail to reach character selection.

This action automatically updates `runtime/GameServer/Config/UnifiedServer.json` to match your network configuration.

### 6.3 Open Windows Firewall Ports (Required for LAN Clients)
Run in an elevated PowerShell prompt on the server machine:

```powershell
New-NetFirewallRule -DisplayName "Luminary FrontServer (5700)" -Direction Inbound -Protocol TCP -LocalPort 5700 -Action Allow
New-NetFirewallRule -DisplayName "Luminary GameServer (4010)"  -Direction Inbound -Protocol TCP -LocalPort 4010 -Action Allow
New-NetFirewallRule -DisplayName "Luminary PatchServer (8080)" -Direction Inbound -Protocol TCP -LocalPort 8080 -Action Allow
```

---

## 7. Start & Verify the Unified Server

1. In Server Manager (`http://127.0.0.1:9090`), open **Dashboard** and click **Start Cluster** (or run `Invoke-RestMethod -Uri "http://127.0.0.1:9090/api/cluster/start" -Method Post -Body "{}" -ContentType "application/json"`).
2. Wait ~10–15 seconds for in-process `GameDBCore` + DB initialization.
3. Verify health in PowerShell:

```powershell
# Check Unified GameServer (1/1) is RUNNING and DB health is reachable
Invoke-RestMethod "http://127.0.0.1:9090/api/status" | Select-Object cluster_state, running_count, total_count

# Check GameServer live telemetry (wait for db_init_complete: true and maintenance_state: 0)
Get-Content ".\runtime\GameServer\Config\LiveTelemetry.json"

# Confirm FrontGateway (5700), GameWorld (4010), and Admin HTTP (9095) are listening
Get-NetTCPConnection -State Listen -LocalPort 5700,4010,9095 | Select-Object LocalAddress, LocalPort, OwningProcess
```

Expected healthy state:
- `cluster_state: "ONLINE"`, `running_count: 1`, `total_count: 1`
- `LiveTelemetry.json`: `db_init_complete: true`, `maintenance_state: 0`, `front_connected: true`, `auth_connected: true`, `db_connected: true`, `fps > 0`
- Zero `[ERROR] [RichODBC] SQLDriverConnect failed` entries in `runtime/GameServer/` logs or `ErrorQuery_*.log`
- Zero crash dumps in `runtime/GameServer/CrashDumps/`

### Optional: Run the Server Manager Unit Tests

```powershell
python -m unittest tools/server_manager/tests/test_manager.py
```

---

## 8. Prepare the Standalone Client, Patching & 2D Map Editor

### 8.1 Initial Client Folder Setup
Create a playable client folder (for local play or zipping to testers):
1. Start with a copy of your base English Luminary client assets.
2. Copy the built standalone client and launcher into the root of that folder:
   - `runtime\Client\Goonzu_Client.exe` -> `<ClientFolder>\Goonzu_Client.exe`
   - `tools\launcher\LuminaryLauncher.exe` -> `<ClientFolder>\LuminaryLauncher.exe`
3. Create `<ClientFolder>\launcher.ini`:

```ini
[Server]
ServerIP=192.168.1.14
PatchURL=http://192.168.1.14:8080/patch/manifest.json
GameExe=Goonzu_Client.exe
Windowed=1
```
*(Replace `192.168.1.14` with `127.0.0.1` for local play or your server's LAN IP.)*

### 8.2 Distributing Incremental Updates via `patch_files/`
Whenever you rebuild `Goonzu_Client.exe` or edit client data/text files:
1. Copy changed files preserving relative paths into `patch_files/` inside the repo (for example: `patch_files\Goonzu_Client.exe`, `patch_files\TextMgr\TextMgr_Item_ENG.ntx`, `patch_files\NPCGroup\npcserverreward606.txt`).
2. In Server Manager -> **Config & Network**, click **Rebuild Patch Manifest** (or `POST http://127.0.0.1:9090/api/patch/rebuild`).
3. Verify `http://<SERVER_IP>:8080/patch/manifest.json` returns HTTP 200 with updated SHA-256 hashes and the `delete_files` cleanup list.

### 8.3 Launch & Log In
1. Always run **`LuminaryLauncher.exe`** (do not launch `Goonzu_Client.exe` directly unless `ServerIP.dat` already points to your server).
2. Click **Update & Play**. The launcher verifies/downloads changed files via SHA-256, removes any legacy Valofe/Steam files listed in `delete_files`, writes `ServerIP.dat` (24-byte NCR encrypted format) and `fullscreen.txt`, and launches `Goonzu_Client.exe`.
3. Log in with a seeded account (`admin` / `admin123` or `player1` / `player123`), select **Global**, create your character, and enter the world.

### 8.4 Built-in 2D Map Editor (`cltMapEdit`)
You can open the client's native 2D Tile & Collision Editor alongside a live client without disturbing server mode:
- **Via Server Manager:** Open the **Map Editor** tab, pick a `.map` file, and launch **Native 2D Tile & Collision Editor (`cltMapEdit`)**, then use the sync button to publish updated `.map` / `mapinfoE.txt` / `GateInfoE.txt` files to `Luminary_Client` and `patch_files/`.
- **Via Command Line:** Run `Goonzu_Client.exe -mapedit` (opens `MainMap.map` by default) or `Goonzu_Client.exe -mapedit Map\YourMap\YourMap.map` from your client directory.

---

## 9. Using the Server Manager

- **Dashboard:** Cluster start/stop/restart, graceful shutdown/cancel, service health matrix, live FPS/NPC/player telemetry, and online player kick/ban.
- **Services & Logs:** Per-service status/PID/CPU/RAM/ports in boot tier order and unified real-time log viewer with clear/download.
- **Events & Schedule:** Trigger **Dark Army**, **Bonus Hunting EXP**, and **Bonus Manufacture EXP** immediately, save the automated **3x/day schedule** (`tools/server_manager/event_schedule.json`), and configure the **Dormancy Event (Returning Players)** (enable/disable, date window, 22-item catalog, and per-account Dormancy points/state).
- **Admin & GM:** Broadcast announcements, toggle maintenance, run any of **52 verified GM commands**, toggle **GM Mode** (`/gm`, `/gmmode`), **Restore Organs** (`/restoreorgans`, with offline DB fallback), give items (`/giveitem` with grade, element 1–10, and warranty removal), wipe inventories (`/wipeinv`), and skip a quest step with rewards (`/questskip`).
- **NPC Shops:** Inspect and add/remove items sold by system NPC merchants.
- **Towns & Ranks:** Inspect and open all **42 towns**, fund town treasuries, manage stock IPOs & share adjustments, and assign or vacate all **16 `RANKTYPE_*`** town governance positions.
- **Content Visibility:** Hide or unhide pre-release **Items**, **Mobs**, and **Hunting Grounds / Dungeons** with automatic `.orig.bak` backups, `visibility_state.json` tracking, and LAN patch sync.
- **Map Editor:** Launch/sync the native 2D `cltMapEdit` editor, inspect binary `.map` headers, edit `mapinfoE.txt` map settings, create/edit/delete `GateInfoE.txt` portals & dungeon entrances, and 1-click clone existing dungeon maps.
- **Database & Accounts:** Inspect SQL health, create new accounts, search accounts/characters, reset account passwords, and inspect character inventories.
- **Config & Network:** Sync IPs across `UnifiedServer.json`, edit `UnifiedServer.json` cleanly, and rebuild the LAN patch manifest.

---

## 10. Troubleshooting

| Symptom | Likely Cause | Fix |
|---|---|---|
| Login & World list work, but selecting **Global** never reaches Character Selection (especially from another PC) | `UnifiedServer.json` has `public_ip: "127.0.0.1"` instead of the host's LAN IP, or firewall blocks port `4010` | Set **Public IP** to your server LAN IP in **Config & Network -> Sync IPs & Paths**, restart the server, and allow TCP `4010` in Windows Firewall. |
| World Selection works, or Front/Game handshake immediately disconnects after a rebuild | Client PC is running an outdated `Goonzu_Client.exe` (struct mismatch or missing mandatory ECDH P-256 / AES-256-GCM support) | Stage the new `Goonzu_Client.exe` into `patch_files/`, rebuild the manifest, and launch via `LuminaryLauncher.exe` -> **Update & Play**. |
| `Goonzu_Server.exe` fails to connect to SQL or account logins hang | SQL Server Mixed Mode Authentication is disabled, `.\SQLEXPRESS` is stopped, or `migrate_password_hashing.sql` / `setup_db.ps1` wasn't run | Enable Mixed Mode Auth, restart `MSSQL$SQLEXPRESS`, and re-run `.\scripts\setup_db.ps1`. |
| Unified `AccountDBPool` or `GameDBCore` logs `[RichODBC] SQLDriverConnect failed (ret=-1)` and `Goonzu_Server.exe` stalls before port `4010` / `LiveTelemetry.json`, even though `/api/db/health` says `reachable: true` | `/api/db/health` uses Windows Auth (`-E`), while C++ services use SQL login `GZServer`; `GZServer` lacks `db_owner` mappings or the 3 DBs were overwritten/recreated without GoonZu schemas | Test with `sqlcmd -S .\SQLEXPRESS -U GZServer -P um7aZd/ -d GZAccountDB`; if login fails or tables are missing, drop empty DBs if appropriate and re-run `.\scripts\setup_db.ps1 -ServerInstance ".\SQLEXPRESS"`. |
| `FileNotFoundError` in Server Manager tools or unit tests reading `runtime/GameServer/Data/*` | Repository or client folder was moved/renamed and NTFS junctions still point to the old path | Re-run `.\scripts\sync_gameserver_assets.ps1 -ClientDir "<NewPath>"` and click **Sync IPs & Paths** in Server Manager. |
| `scripts/build.ps1` says `MSBuild.exe not found` | Using VS 2022 Community/Pro/Enterprise instead of VS Build Tools | Update `$msbuild` path on line 15 of [`scripts/build.ps1`](../scripts/build.ps1). |
| Compiler/linker errors on `ddraw.h`, `dsound.h`, or `DxErr.lib` | Missing DirectX SDK (June 2010) | Install Microsoft DirectX SDK (June 2010) to `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\`. |
| Server exits unexpectedly | Runtime exception | Check Server Manager logs and the symbolicated stack trace in `runtime/GameServer/CrashDumps/*.crash.txt`. |
| Garbled Korean comments or failed edits when contributing C++ code | Legacy `.cpp`/`.h` files saved as UTF-8 instead of CP949 | Edit legacy `src/GoonZuWorld/` and `src/Libs/` files preserving **CP949 + CRLF** encoding. |

---

## Related Documentation

- [`README.md`](../README.md) — Project overview, feature summary, and quick start
- [`FEATURE_MAP.md`](FEATURE_MAP.md) — Source-level index of every feature area, protocol message, and catalog under `src/`
- [`REFACTOR_AUDIT.md`](REFACTOR_AUDIT.md) — Phase 1 codebase refactor audit report
- [`REFACTOR_CHANGELOG.md`](REFACTOR_CHANGELOG.md) — Verified commit ledger for dead-code cleanup & safety fixes
- [`CONTRIBUTING.md`](../CONTRIBUTING.md) — Pull request workflow, encoding rules, and verification checklist
