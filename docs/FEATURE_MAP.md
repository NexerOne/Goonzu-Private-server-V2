# FEATURE MAP

Fast lookup index of every feature area in `src/`, generated from the current
working tree (2,854 source files under `src/`).

> **Unified architecture:** the 7 standalone legacy daemons (`FrontServer`,
> `AuthServer`, `AccountDBManager`, `GameDBManager`, `LogDBManager`,
> `MasterServer`, `ServerAgent`) are gone. Everything now runs in one native
> **x64** process, `Goonzu_Server.exe`, through `GoonZuWorld/Server/Unified/`
> (`FrontGateway`, `AuthService`, `AccountDBPool`, `PasswordHash`,
> `AdminHttpServer`, `InProcessDBBus`, `GameDBCore.lib`). Client <-> server
> traffic uses ephemeral **ECDH P-256 + HKDF-SHA256 + AES-256-GCM**;
> account credentials use **PBKDF2-HMAC-SHA256**.

**How "live" is defined:** a file counts as live when the project that builds it
lists it under `<ClCompile>` / `<ClInclude>`. It means *a project compiles it*,
not that it runs.

---

## At a glance

| | Files | Lines |
|---|---|---|
| **Live** (compiled by some project) | **2,682** | **1,008,056** |
| Dead (no project compiles it) | 173 | 23,525 |
| **Total under `src/`** | **2,855** | **1,031,581** |

| Code surface | Count |
|---|---|
| `GAMEMSG_*` game messages (Client <-> Server) | **1,702** |
| `DBMSG_*` database messages | **1,425** |
| `SRVAL_*` server response values | **894** |
| `MAPINDEX_*` map identifiers | **40** |
| Project files (`.vcxproj`) | **9** |

The dead count is dominated by vendored third-party trees, not game code:
`src/Libs/NLib` carries 94 of the 173 dead files (the NkCore SDK and the Lua
runtime keep reference copies that are not all compiled), and `src/Libs/Unzip`
carries 3. Game code proper is almost entirely live.

---

## Features by folder

| Feature area | Live | Dead | Lines |
|---|---|---|---|
| `GoonZuWorld/Client/` | 1,287 | 49 | 388,625 |
| `GoonZuWorld/Server/` | 353 | 9 | 234,132 |
| `GoonZuWorld/common/` | 350 | 3 | 204,357 |
| `GoonZuWorld/CommonLogic/` | 335 | 1 | 92,028 |
| `Libs/NLib/` | 189 | 94 | 53,585 |
| `GoonZuWorld/Lib/` | 91 | 7 | 38,172 |
| `Libs/ITZNetLib/` | 48 | 0 | 6,670 |
| `GoonZuWorld/GMSystem/` | 8 | 0 | 3,046 |
| `GoonZuWorld/mapEdit/` | 8 | 0 | 2,263 |
| `Libs/Unzip/` | 2 | 3 | 2,212 |
| `Libs/RichODBC/` | 2 | 1 | 1,073 |
| `Launcher/` | 2 | 0 | 757 |
| `Libs/NStatistics/` | 4 | 0 | 542 |
| `Libs/Common/` | 1 | 1 | 277 |
| `GoonZuWorld/` (loose headers) | 1 | 4 | 3,685 |

---

## Where a feature lives

| Feature | Entry point |
|---|---|
| **Server bootstrap / per-tick loop** | `common/main.cpp` (`WinMain`), `Server/Server.cpp` |
| **Front gateway (login, worlds, patches)** | `Server/Unified/FrontGateway.cpp` |
| **Auth + accounts** | `Server/Unified/AuthService.cpp`, `AccountDBPool.cpp`, `PasswordHash.cpp` |
| **Admin HTTP API** | `Server/Unified/AdminControlServer.cpp` (`127.0.0.1:9095`) |
| **Database bus (in-process)** | `Server/Unified/InProcessDBBus.cpp`, `Server/GameDBCore/` |
| **Network sessions / buffers** | `Libs/ITZNetLib/` (`ITZSession`, `ITZRecvBuffer`, `ITZSendBuffer`, `ITZNetworkThread`) |
| **Network crypto** | `Libs/ITZNetLib/ITZEncrypt.cpp` (ECDH P-256 + HKDF-SHA256 + AES-256-GCM) |
| **Characters / monsters / NPCs** | `common/Char/` (`CharCommon`, `CharServer`, `CharManager`, `KindInfo`, `MonsterGroupManager`, `NPCManager`) |
| **Maps, tiles, collisions** | `common/Map/` (`Map`, `MapManager`, `MapTypeManager`, `TileSet`, `GateManager`, `FieldObject`) |
| **Combat** | `Server/Server-Attack.cpp`, `common/Char/CharServer/CharServer-Attack.cpp`, `common/Skill/` |
| **Items / inventory / boxes** | `common/Item/` (`ItemCommon`, `ItemClient`, `Item-Manager`, `ItemUnit`, `Item-Make`, `cltSetItem`) |
| **Giant Raccoon event** | `Server/Event/GiantRaccoon/GiantRaccoonEvent.cpp` |
| **Dark Army (`BlackArmy`)** | `CommonLogic/BlackArmy/BlackArmy.cpp` |
| **Event scheduling (3x/day)** | `tools/server_manager/event_scheduler.py` (Python, drives `GMOrder`) |
| **Quests** | `common/Quest/`, `CommonLogic/PartyQuestMgr/` |
| **Guilds, families, marriage** | `CommonLogic/Guild/`, `common/Family/`, `CommonLogic/Marriage/` |
| **Towns, city hall, ranks** | `CommonLogic/Cityhall/`, `CommonLogic/Village/`, `common/Rank/`, `Server/ServerDB/ServerDB-Cityhall.cpp` |
| **Economy: stock, banks, real estate** | `CommonLogic/Stock/`, `CommonLogic/Cityhall/`, `common/PrivateTradeOrderMgr/` |
| **Hunting grounds, fishing, farming** | `common/HuntMapInfo/`, `common/Fishing/`, `common/Farming/` |
| **Gacha (2 systems)** | `Server/GachaManager/`, `Server/Gacha2Manager/` |
| **Daily quests (3 systems)** | `common/DailyQuest/`, `common/DailyQuest2/`, `common/DailyQuest3/` |
| **Map editor (in-client)** | `mapEdit/` (`cltMapEdit`), launched with `-mapedit` |
| **Client interface** | `Client/ninterface/` (new UI) and `Client/Interface/` (legacy UI, still live) |
| **Client rendering** | `Client/Draw/`, `Lib/NGraphics/` (`NGraphics` 16-bit software rasterizer) |
| **Client networking** | `Client/Client-Winsock.cpp` (`cltClient` to `FrontGateway`) |
| **Auto-patching launcher** | `Launcher/` (`LuminaryLauncher`, WinHTTP + BCrypt + NCR) |
| **Patch server + manifest** | `tools/server_manager/patch_server.py` (`0.0.0.0:8080`) |
| **Unified Server Manager UI** | `tools/server_manager/static/` (`127.0.0.1:9090`) |

---

## The three parallel quest systems are not duplicates

They share a naming pattern and nothing else. Each has its own wire protocol,
its own server files and its own DB files, and each is instantiated separately in
`CommonLogic.cpp`:

| System | Based on | Slots | Wire protocol |
|---|---|---|---|
| `DailyQuest` | `MonsterKind` | 50 | `GAMEMSG_*DAILYQUEST*`, `DBMSG_*DAILYQUEST*` |
| `DailyQuest2` | `MonsterKind` | 30 | `GAMEMSG_*DAILYQUEST2*` |
| `DailyQuest3` | **`ItemUnique`** | 100 | `GAMEMSG_*DAILYQUEST3*` |

Merging them would mean renumbering wire protocol IDs, which breaks the client.

The same applies to `GachaManager` vs `Gacha2Manager`, and to `Client/Interface`
vs `Client/ninterface`: parallel features, both compiled, both used.

---

## Where to start for a given task

| You want to... | Start here |
|---|---|
| Add or change a client <-> server message | `CommonLogic/MsgType*.h` + `Server/Server-*.cpp` + the matching `Client/Client-*.cpp` |
| Add or change a DB message | `Server/Protocols/*.h` + `Server/GameDBCore/DBMsg*.cpp` + `Server/ServerDB/ServerDB-*.cpp` |
| Add a new NPC shop item | `CommonLogic/SystemNPC/` |
| Add a map or portal | `common/Map/` + `Data/mapinfoE.txt` / `GateInfoE.txt` |
| Add a monster or drop | `common/Char/KindInfo/` + `Server/Event/GiantRaccoon/GiantRaccoonDrop.txt` |
| Change combat damage | `Server/Server-Attack.cpp` |
| Add a GM command | `Server/Server-GameMaster.cpp` (in-game) or `tools/server_manager/gm_catalog.py` (manager) |
| Change the client UI | `Client/ninterface/` for new dialogs |
| Touch a struct on the wire | `CommonLogic/MsgType*.h` -- then rebuild every consumer |

---

## Dead code: what remains and why it was kept

The codebase went through a large dead-code sweep. What is left uncompiled is
almost all vendored third-party code, plus two files that look dead but are not:

- `Client/Interface/RichEditChatMgrDlg/RichEditChatDataMgr.cpp` and
  `Client/NStructureDlg/Guild/MyGuild/MyGuildMasterHuntMap.cpp` are in no project,
  but live files name their classes (`CRichEditChatDataMgr`,
  `CNMyGuildMasterHuntMap`). They are kept until those call sites are reviewed
  individually -- a name match alone cannot tell a live instantiation from a
  forward declaration.

- `Client/Interface/` and `Client/ninterface/` both exist and both compile. That
  is not duplication: the legacy UI is still referenced by `Client.cpp`,
  `Client-System.cpp` and `MouseOperation.cpp`.

- The vendored trees (`Libs/NLib/NTech`, `Libs/RichODBC`, `Libs/Unzip`) are
  third-party and are deliberately out of scope for the cleanup.

Before removing anything here, verify it three ways: the project that compiles it,
the `#include` that reaches it (resolved against the including file's own
directory, not just by basename), and the class that names it. A filename can
exist twice in the tree and only the spelled include path tells you which copy a
file actually receives -- that mistake cost a build during the sweep.
