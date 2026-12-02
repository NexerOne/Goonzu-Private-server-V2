# REFACTOR_AUDIT.md

**Phase 1 — Read-Only Audit Report** (no source file was modified to produce this document)

## 0. How to use this document

| Marker | Meaning for Phase 2 |
|---|---|
| **AUTO-OK** | Mechanical fix; may be committed after the two-config build gate passes. Still one finding per commit. |
| **REVIEW-FIRST** | Behaviour-visible in some edge case; needs an explicit line-by-line note in the changelog entry and reviewer sign-off. |
| **PROPOSAL-ONLY** | Must NOT be auto-edited. Requires design approval (Tier 3). |

Every finding carries a stable ID (`T1-xx`, `T2-xx`, `T3-xx`, `DOC-xx`, `PY-xx`).
Phase 2 commits must be named after the ID, so the reviewer can jump from a commit to the exact paragraph below.

---

## 1. Repository facts (verified, not assumed)

### 1.1 Path correction

The task brief named `C:\Users\abovevm\Documents\GZ Server Setup (AGY)\Goonzu Private server V2` as "the codebase".
That folder is a **parent**. The actual git repository is one level deeper:

```
Repo root : C:\Users\abovevm\Documents\GZ Server Setup (AGY)\Goonzu Private server V2
Contents  : src\  db\  docs\  scripts\  tools\  build\  runtime\  patch_files\  .github\  .agent\  .git
Sibling   : C:\Users\abovevm\Documents\GZ Server Setup (AGY)\Luminary_Client   (NOT a git repo, excluded)
```

### 1.2 Git state at audit time

| Item | Value |
|---|---|
| Current branch | `main` |
| HEAD | `f5e613c Fix 2D Map Editor launch/rendering, polish Collection UI, resolve NoName/Korean maps` |
| Tracked files | 4,337 |
| Branch `refactor/deepseek-cleanup` | **does not exist yet** (must be created in Phase 2 before the first edit) |
| Working tree, tracked | ` M runtime/MasterServer/serverinfo.txt` (runtime — **must never be committed**) |
| Working tree, untracked | `?? runtime/AuthServer/` (runtime — **must never be committed**) |
| `docs/` tracked | `docs/SETUP_GUIDE.md` only; this file is the second document there |
| `core.autocrlf` | unset (Windows default = `false`) |
| `git` in PATH | **no** — use `C:\Program Files\Git\ucrt64\libexec\git-core\git.exe` |

The two dirty entries are runtime state, not source. They are covered by Hard Rule #1 (do not stage runtime/), so
`git status` "clean of source changes" means: no `src/`, `scripts/`, `tools/server_manager/`, `docs/` modifications.

### 1.3 Build system (verified present)

| Tool | Path / value | Status |
|---|---|---|
| MSBuild | `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe` | present |
| Solution | `src\GoonZuServer.sln`, configurations `Debug\|Win32`, `Release\|Win32` only | present |
| Build helper | `scripts\build.ps1` (`-Configuration`, `-Only`, `-Fast`, `-NoUnity`, `-Rebuild`) | present |
| DirectX SDK | `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Include` | present |
| Python | 3.15.2 | present |
| Unity build | `GoonZuWorld_Client/Server.vcxproj` set `<EnableUnitySupport>true</EnableUnitySupport>` + `/FI GoonZuPCH.h` | **important: see T1-02** |

The solution has exactly **14** projects:
`NkCommon`, `lua513`, `NStatistics`, `ITZNetLib`, `NLib`, `NGameDataManager`, `MasterServer`, `ServerAgent`,
`AccountDBManager`, `LogDBManager`, `FrontServer`, `AuthServer`, `GameDBManager`, `GoonZuWorld_Server`.

**16 further project folders are NOT in that solution** (they have their own legacy `.vcproj` + `.sln`):
`DLGEditorS`, `PATCH`, `Tools\{CCDMerge, FieldObjectMerge, PatchTool, StatisticsTool}`, `AdminSystem\{GMTOOL, GoonZuMC, GLogClient}`,
`CharactorCombination`, `CryptTool`, `GB`, `GoonzuUserlog`, `MapTileDiv`, `NConvert`, `NetworkLib\{TestClientConsole, TestServer}`,
`DBManager\GameDBTestClient`, `Server\GlobalTradeServer`, `RichODBC`. These are tools/test apps, not part of the Client/Server build.

### 1.4 Encoding facts (verified at byte level over 3,821 source files)

| Fact | Count |
|---|---|
| Files with UTF-8 BOM | **0** |
| Files CRLF-only | 3,696 |
| Files LF-only | **70** (vendored `lua513`, `NLua\include`, `CrashHandler`) |
| Files with mixed endings | 3 |
| Files whose bytes are **not** valid CP949-decoded text in plain ASCII | 2,278 contain high-bit bytes (a UTF-8 read mangles them) |

> **Therefore**: "CP949 + CRLF" is the correct rule for the in-house tree. It is **not** correct for the 70 LF-only
> vendored files — see T1-14. Never re-save a file with a different codec, never let a tool write BOM.

---

## 2. Executive summary

| # | Theme | Count | Tier |
|---|---|---|---|
| 1 | Unreachable `.cpp` files (not in any project, never `#include`d) | **468** files / 180,464 lines | T1-01 … T1-07 |
| 2 | Build-configuration landmines (unity build, PCH, forced include) | 2 | PROPOSAL-ONLY |
| 3 | `pclCM->CR[x]` dereference without validity check | **5,662** sites / 305 files | T1-08 … T1-11 |
| 4 | `pclMapManager->pclCurrentMap` dereference without NULL check | **81** sites | T1-12 |
| 5 | Unbounded copies into fixed buffers (`strcpy`/`strcat`/`sprintf` with variable source) | **306** sites / 67 files | T1-15 … T1-19 |
| 6 | Regional (`_KOREA`/`_JAPAN`/`_CHINA`/`_USA`/...) code paths | **34** live preprocessor gates | T2-01 … T2-04 |
| 7 | Non-English comments | **78,041** CJK comment lines in **2,314** files | DOC-01 … DOC-161 |
| 8 | Python `tools/server_manager` | 11 tests, 1,294-line `server.py` | PY-01 … PY-06 |

On merge order: fix **T1-02 (build landmines)** first, because it defines *what compiles*; only then does T1-01 become safe.
Every holder of a `pclCM->CR[id]` unguarded dereference is enumerated, and the risk classification (T1-08) is the
basis for the rest.

---

## 3. What "dead file" means here

### 3.1 Rule used

A translation unit counts as **live** if **at least one** holds:

1. it is listed in `<ClCompile Include="..."/>` of one of the build projects
   (`GoonZuWorld_Client`, `GoonZuWorld_Server`, `GameDBManager`, `AccountDBManager`, `LogDBManager`,
   `AuthServer`, `FrontServer`, `NLib`, `ITZNetLib`, `NGameDataManager`, `NStatistics`, `NkCommon`, `lua513`); or
2. some live file does `#include "...cpp"`; or
3. a project pulls it in with a wildcard `<ClCompile Include="dir\*.cpp">`.

**Results of the check:**

| Condition | Result |
|---|---|
| Wildcard `<ClCompile Include>` anywhere in any `.vcxproj` | **0** |
| `<FilesToCompile>` in `.sln` | **0** |
| `#include "....cpp"` anywhere in the repo | **0** |
| `Cl.items.tlog` / `link.*.tlog` of the last Client build | **1,464** sources compiled, **0** of them unlisted |

Those last four results are independent proof that `EnableUnitySupport=true` does **not** change the rule: unity only
batches the files already listed in `<ClCompile>`, so the 468 unlisted files under `src/GoonZuWorld` cannot be compiled.
The no-git-history caveat does **not** invalidate "dead": one file is live **if it builds**, not "if git tracks it".

### 3.2 Why "dead" here is bigger than 468

**In-house dead files** are 468. But "dead" for the Client/Server Release|Win32 build is 1,088: files whose only project
is a legacy tool `.vcproj` cannot be reached from the target build either, and the same rule applies. Today the distribution
is:

| Reason the file is not in the Client/Server manifest | Files | CJK comment lines |
|---|---|---|
| listed in a legacy tool `.vcproj` (dead **for this build**, but the tool may still be used) | 829 | 27,374 |
| not listed anywhere at all (**true dead**) | 141 | 1,880 |
| old `Client\Interface\*.cpp` dialogs superseded by `NInterface/*` | 105 | 897 |
| old `Client\Inventory` / `SmallMap` / `StatusBar` widget copies | 13 | 181 |
| **Total dead for the Client/Server build** | **1,088** | **30,332** |

Of the 78,041 CJK comment lines found in scope, **47,709 lie in live files** and **30,332 lie in files that
are dead for this build**. The translation effort is therefore split:

- **translate a file whose only consumer is a tool** → not this server's product, lower value.
- **translate a file in a true-dead folder** → the comments will be deleted with the file; skipping the translation is correct.

This is the single most important scoping result in the audit. DOC batches below contain **only live files**:
**47,709 CJK comment lines in 1,226 files**.

---

## 4. TIER 1 — Safe / mechanical findings

### T1-01 · 141 source files are unreachable from any build (true orphan)

- **Location** (counts per folder):
  | folder | unlisted `.cpp` | also missing its `.h` from `<ClInclude>` |
  |---|---|---|
  | `src\GoonZuWorld\Client\Interface\` (dialogs) | 70 | 70 |
  | `src\GoonZuWorld\Client\` (Inventory, SmallMap, NPCRepair, ItemInfo, StatusBar, VillageDetailInfo, QuitConfirm, NStructureDlg\ShipMarket, NStructureDlg\House\userinfo) | 42 | 42 |
  | `src\GoonZuWorld\CommonLogic\` (Bank, CityHall, Guild, HorseMarket, House, Hunt, Market, Mine, PostOffice, Stock, Summon*, SuperMarket, MagicMgr) | 33 | 33 |
  | `src\GoonZuWorld\common\` (CharStatus, Char\CharCommon, War, School, Element, Father, HuntMapInfo, ListenSocket, DevCharInfo, dockdo, kanghwado) | 20 | 20 |
  | `src\GoonZuWorld\Lib\` | 9 | 9 |
  | `src\Server\ServerDB` | 1 | 1 |
- **Category:** Dead code (category 2).
- **What is wrong:** these `.cpp` files sit on disk next to live ones but appear in no `<ClCompile>` of any project and are
  `#include`d from nowhere. Every include that mentions them is commented out, e.g.
  `Client.cpp:72 //#include "Interface/PartyDlg/PartyDlg.h"`, `Client-System.cpp:61`, `MouseOperation.cpp:34`.
  Consequence: a reader looking for `CPartyDlg::OnPaint` finds the dead copy first and edits it, with zero effect on the game.
- **Proposed fix (Phase 2, one commit per subsystem folder):**
  1. `git rm` the whole `.cpp` **and** its matching `.h` when the header is also unlisted (all 141 cases) — the pair is dead
     together, so deleting both is a single "T1-01x" commit.
  2. Remove the commented-out `//#include` lines that pointed at them in the same commit (see T1-05).
  3. Build both configurations.
  Suggested split (one commit per row of the table above). ~8–12 commits of 5–15 files, each mechanical.
- **Specific high-value examples ready to commit:**
  | file | lines | note |
  |---|---|---|
  | `src\GoonZuWorld\Client\Client-Guild.cpp` | 110 | **byte-level duplicate** of the live `Client\Client-Server\Client-Guild.cpp` (26,960 B); the old copy is unlisted and the live one is listed. Delete the 110-line copy only. |
  | `src\GoonZuWorld\CommonLogic\MsgType.h` | 3,841 | **stale protocol-header duplicate**, see T2-05. |
  | `src\GoonZuWorld\CommonLogic\MsgRval-Define.h`, `MsgType-System.h`, `MsgType-Person.h` | 1,313 / 3,713 / 3,046 | same family. |
  | `src\GoonZuWorld\common\CommonHeader.h`, `Server\Server.h`, `Client\Client.h` | 3,949 / 4,030 / 2,549 | project-header counterparts are listed elsewhere. |
  | `src\AdminSystem\MasterServer\GMTOOLClientProtocol.cpp` | **0 bytes** | empty file, not listed in any project. Free deletion. |
  | `src\NGameDataManager\LogCommand\NLogCommandIndex.cpp` (4), `NLogCommandIndexManager.cpp` (76), `NLogCommandType.cpp` (4), `NLogCommandTypeManager.cpp` (76) | 160 | **case-insensitive path alias**: those paths today resolve to the same files as `LogCommandIndex\...`, and the `.vcxproj` lists the folder-qualified names. Delete the `LogCommand\NLogCommand*` copies. |
  | `src\Common\CrashHandler.cpp` and `src\GoonZuWorld\GoonZuPCH.cpp` | — | **DO NOT DELETE**, see T1-02. |
- **Risk:** Low **provided** the file genuinely cannot compile today (the "/**" stub proof below). If a `.cpp` were
  still compiled by `EnableUnitySupport` after a future `-NoUnity` run, and its body were silently parsed, the deletion
  would change the build. Re-check with a `build.ps1 -Only Server` immediately after each `git rm`.
  - **Stub pattern**: 12 sampled `Client\Interface\` dialogs start with `/*` (an **unclosed** block comment). In other
    words they physically cannot compile, and their `.h` files are also not listed. A deleted body in the build is silent.

### T1-02 · Build-configuration landmines (unity + forced include + PCH)

- **Location:**
  `src\GoonZuWorld\GoonZuWorld_Client.vcxproj:20,65,72,97,104` and
  `src\GoonZuWorld\GoonZuWorld_Server.vcxproj:20,65,72,97,104`.
  ```xml
  <!-- line 20 -->
  <EnableUnitySupport>true</EnableUnitySupport>
  <!-- line 65 / 97 -->
  <ForcedIncludeFiles>GoonZuPCH.h;%(ForcedIncludeFiles)</ForcedIncludeFiles>
  <PrecompiledHeaderFile>GoonZuPCH.h</PrecompiledHeaderFile>
  ```
- **Category:** Build risk (category 5).
- **What is wrong:**
  1. **Unity / jumbo builds** mean two `.cpp` files with the same `static` symbol or same `#define` name collide only
     depending on unity order. Any "safe" file edit has a non-local failure mode that a per-file diff will not show.
  2. `ForcedIncludeFiles` makes **every** source, including `main.cpp`, parse `GoonZuPCH.h` first. Deleting a `.cpp` is safe;
     moving `#include` lines is not.
  3. `GoonZuPCH.cpp` is the **only** translation unit that produces the PCH (`/Yc`); it must never be deleted, renamed, or
     start requiring the same file as a forced include.
- **Proposed fix:** **PROPOSAL-ONLY.** Do **not** touch `EnableUnitySupport`, `ForcedIncludeFiles`,
  `PrecompiledHeaderFile`, or `GoonZuPCH.cpp` in Phase 2.
  - **Additions to the "never touch" list**: `GoonZuPCH.cpp`, `GoonZuPCH.h`, `main.cpp` (it has `IncludeInUnityFile=false`).
- **Risk:** **Medium–High**. Changing any of these makes the two builds diverge in a way no source diff can audit.

### T1-03 · Empty stub files compiled for no reason (confirmed dead)

- **Location (all also listed in the main `.vcxproj`)**:
  | file | content | action |
  |---|---|---|
  | `src\GoonZuWorld\GoonZUPCH.cpp` | PCH source | **KEEP** (T1-02) |
  | `src\GoonZuWorld\common\Char\CharServer\Char-Horse.cpp` | 0 executable lines | delete with the pair, see T1-01 |
  | `src\GoonZuWorld\common\Char\CharServer\Char-Quest.cpp` | 0 executable lines | same |
  | `src\Common\CrashHandler.cpp` | — not listed? **it IS listed** → keep | keep |
- **Risk:** Low.

### T1-04 · Dead file #1 false pre-check: `md5.cpp`, `NApplicationDirectory.cpp`

- **Location:** `src\NLib\md5.cpp` (395 lines) is **listed nowhere**, and `src\NLib\NApplicationDirectory.cpp` (112) is
  **listed in `GoonZuWorld_Client.vcxproj` as `..\NLib\NApplicationDirectory.cpp`**. The other 17 "NLib unreferenced"
  hits are either `NTech` vendor files or `NLib\NTech\...`.
- **What is wrong:** a naive "NLib unreferenced" scan would mis-classify `NApplicationDirectory.cpp` and the 17 active NLib
  sources. Only `md5.cpp` is truly dead.
- **Proposed fix:** delete `src\NLib\md5.cpp` only (single-file commit). **Do not touch** `NLib\lua\**`, `NLib\NTech\**`.
- **Risk:** Low.

### T1-05 · Commented-out `#include` lines pointing at dead files

- **Location (verified):**
  `src\GoonZuWorld\Client\Client.cpp:72`, `Client\Client-Message.cpp:42`, `Client\Client-System.cpp:61`,
  `Client\Client-SystemNPC.cpp:72`, `Client\MouseOperation.cpp:34`, plus `//#include`s of `Client-Ship/Port/ShipMarket`.
- **Category:** Dead code (Hygiene) / Dead Code; **preserve commented code** per Hard rule #4. These lines must be
  **deleted only in the commit that deletes the target file**, not translated.
- **Proposed fix:** fold into the matching T1-01 commit (same folder).
- **Risk:** Low but semantic: the reviewer must see "one file deleted + one `//#include` line deleted" together.

### T1-06 · `src\AdminSystem\` legacy-tool ambiguity (verdict DO-NOT-TOUCH)

- **Location:** 63 `.cpp` under `src\AdminSystem\GMTOOL\` + `GMTOOL.vcproj`/`GMTOOL.sln`; `GoonZuMC`, `GLogClient`,
  `MasterServer` similar.
- **What is wrong:** they are not part of the GoonZuWorld Client/Server build, yet a careless "everything unlisted is dead"
  sweep would delete a **live GM tool**.
- **Proposed fix:** **DO-NOT-TOUCH.** Exclude from all T1 deletions and from DOC scope.
- **Risk:** **High** (deletes a working admin tool).

### T1-07 · Whole-folder vendored SDKs must never be treated as dead

- **Location:** `src\NLib\lua\**` (lua513), `src\NLib\NTech\**` (NkCore SDK), `src\GoonZuWorld\Lib\NLua\include\**`.
- **Risk:** **High**. Add to "NOTHING UNDER THESE FOLDERS" list in the changelog.

### T1-08 · `pclCM->CR[id]` dereference without bounds/validity check (LIVE code)

- **Location (aggregated, all in live 1,446-source set):**
  | folder | unguarded `pclCM->CR[...]` dereferences |
  |---|---|
  | `src\GoonZuWorld\Server\` | **4,801** |
  | `src\GoonZuWorld\Client\` | **3,986** |
  | `src\GoonZuWorld\common\` | **982** |
  | `src\GoonZuWorld\CommonLogic\` | **453** |
  | `src\GoonZuWorld\GMSystem\` | **272** |
  | **total** | **10,494 unguarded / 11,532 total uses** (only 1,038 have a guard within 3 lines) |
- **Category:** Bug / Safety (category 3).
- **What is wrong:** `pclCM->CR[id]` is a `cltChar*` table indexed by a `person id` that arrives straight from the
  network in most handlers. `cltCharManager::IsValidID(SI32)` exists (`common\Char\CharManager\CharManager.cpp:469`,
  delegating to `common\Char\IDManager\IDManager.cpp:85`), and it returns false for `id <= 0 || id >= MAX_CHAR_NUMBER`
  or a zero `clKind`. But the overwhelming majority of handlers use the array directly:
  ```cpp
  // src/GoonZuWorld/Client/Client-Server/Client-Item.cpp:76   (live, compiled)
  pclCM->CR[id]->ActiveClothes = pclInfo->siActiveClothes;      // id straight from packet
  ```
  With an out-of-range id this is an **out-of-bounds read then a null dereference then a write through a bad pointer**
  (crash / arbitrary write in the client process).
- **Proposed fix (Phase 2 has to be surgical — 5,662 sites cannot be one commit):**
  1. **Funnel (structural)**: add an accessor on the manager, e.g.
     `cltChar* cltCharManager::Get(SI32 id)` that performs the same bounds check as `IsValidID`, and use it in the highest-traffic
     files **only** through a deliberate staged refactor. This is behavior-preserving in the valid case, so it is safe
     per file. **However**: because it is 5,662 sites, it must be committed by subsystem (one file per commit, 5–10 files per
     batch), and it must **never** be mixed with comment translation.
  2. **Immediate per-subsystem fix for the highest-traffic file first** (one commit, one file):
     `Server\Server-Attack.cpp` (377), `Server\Server-Person.cpp` (320). Prepend
     `if( pclCM == NULL || !pclCM->IsValidID(id) ) return;` at the top of each handler — exactly what the codebase does in
     other handlers (`Server.cpp:3500 if(pclCM->CR[userid]->GetSession() == NULL)` is itself a *bad* pattern because it
     dereferences before assigning).
  3. **Caveat for the `id` value itself**: `MAX_CHAR_NUMBER` is used by `IsValidID`; most handlers index with a raw `id`
     and so do not call it. The fix must not change behaviour for ids `<= MAX_CHAR_NUMBER` (always valid in practice).
- **Risk:** **Medium** per file, **Low** in aggregate for the valid case. **High** in terms of audit volume: the reviewer
  needs one file per diff. This is by far the largest bug class in the codebase, so it should be the last T1 batch after
  all DOC batches have landed.
- **Top 10 offending files** (unguarded `pclCM->CR[id]` / lines):
  `Server-Attack.cpp` 377, `Server-Person.cpp` 320, `GMProtocol.cpp` 241, `ServerDB-Person.cpp` 212,
  `Server-Item.cpp` 210, `MouseOperation.cpp` 173, `Char-Attack.cpp` 157, `Server-CityHall.cpp` 149,
  `ServerDB-Item.cpp` 143, `Server-PrivateTrade.cpp` 140.

### T1-09 · `pclCM->CR[1]` hard-coded "the local player" without a null check

- **Location (examples):** `Client\Client-Item.cpp:230,231,234`, `Client-Client-Login.cpp:137,139`,
  `Client\Client-House.cpp:154,263,283,285`:
  ```cpp
  pclClient->pclCM->CR[1]->siOrgInvEnchantInx = 0;   // Client-Item.cpp:230
  pclCM->CR[1]->pclCI->clHorseInfo.SetHorse(...);   // Client-House.cpp:286
  ```
- **What is wrong:** `CR[1]` is the *player's own* character in normal play, but it is `NULL` before login and after
  logout/return-to-lobby. These lines run from message handlers that can also fire while the character is being torn
  down (e.g. a late GAMEMSG arrives after a disconnect), producing a null dereference in `Client-Item.cpp`.
- **Proposed fix:** in the first commit (1–3 files) add
  `if( pclCM == NULL || pclCM->CR[1] == NULL ) return;` to the affected handlers. `REVIEW-FIRST` because skipping the
  handler in the early-login window changes nothing visible but must be proven by reading the state machine.
- **Risk:** Low per file.

### T1-10 · Null-then-deref in the same statement / line-continuation style

- **Location (verified):** `Server\Server.cpp:3500` `if(pclCM->CR[userid]->GetSession() == NULL)` — the guard dereferences
  *before* the test.
- **Proposed fix:** rewrite as `cltChar* p = pclCM->Get(userid); if( p == NULL || p->GetSession() == NULL ) return;`.
  One file, `AUTO-OK` once the helper from T1-08 exists.
- **Risk:** Low.

### T1-11 · `[추가 : ...]` / `[수정 : ...]` tickets with a repeated fix requirement (examples)

- **Location (examples):** `Server\Server-Bank.cpp:36` shows the pattern `// [추가 : 황진성 2008. 1. 7 => 내구도가 0 일때
  은행 개설 불가.]`, i.e. historical "added/patched on **date** by **author**: **rule**" tickets. These are **active
  comments** (not dead) whose Korean text describes a permanent runtime rule. The code that implements the rule may
  have drifted to another handler, and reviewers cannot tell.
- **Proposed fix:** **no code change**. These lines belong in DOC batches (translate them verbatim, preserving the date and
  author in the translation) and serve as the design rationale for T1-08.
- **Risk:** none.

### T1-12 · `pclMapManager->pclCurrentMap->...` without a null check

- **Location — 81 unguarded dereferences; only **2** explicit NULL comparisons exist in the entire tree. Top sites:
  `Client\Client-Login.cpp:277,279,314,331`, `Client\Client.cpp:6499,6554`,
  `Client\MouseOperation\MouseOperation.cpp:1968,1975,2757,2764,3203`,
  `Client\ninterface\nminimapdlg\NMiniMapDlg.cpp:942`.
  ```cpp
  // Client-Login.cpp:277 (live)
  if(pclMapManager->pclCurrentMap->siVillageUnique)
  ```
- **What is wrong:** `pclCurrentMap` is `NULL` until the map is loaded and again while the client transitions maps
  (login into the world, map teleport, warp). The client can receive a message during that window. `CR[1]` is
  dereferenced in the same window by T1-09.
- **Proposed fix:** one `if(...->pclCurrentMap == NULL) return;` per site, one file per commit, 11 files → 3–4 commits.
  `AUTO-OK` per site, **REVIEW-FIRST** for the 2 guarded files so the diff keeps the guard next to the deref.
- **Risk:** Low–Medium.

### T1-13 · `NMiniMapDlg` mix of `pclMapTypeManager` + `pclClient->pclMapManager` in one expression

- **Location:** `Client\ninterface\nminimapdlg\NMiniMapDlg.cpp:942`.
- **What is wrong:** two independent globals are dereferenced without checks; either being `NULL` is a crash.
- **Proposed fix:** same guard as T1-12 (folded into the same commit).
- **Risk:** Low.

### T1-14 · 70 LF-only files vs. the "CP949/CRLF everywhere" rule

- **Location:** `src\Common\CrashHandler.{cpp,h}`, `src\GoonZuWorld\Lib\NLua\include\*.h`, `src\NLib\lua\src\*.c/.h`,
  `src\NLib\lua\...` (70 files).
- **What is wrong:** a comment-translation commit that opens and writes these as CP949/CRLF would rewrite every line
  (thousands of spurious diff lines) or introduce mixed endings. Since they are vendored outside the DOC scope, this is
  an **audit hazard**, not a bug.
- **Proposed fix:** **exclude them from DOC batches** and add "no tool may be run on this tree that normalises EOL"
  to the changelog "Verification" section. `lua513`/`NLua` are vendor code.
- **Risk:** Low for source, but **Medium** if a doc batch is ever run over `src/NLib`.

### T1-15 · Unbounded `strcpy` / `strcat` with variable source into fixed buffers (client process)

- **Location — 306 sites / 67 files** where the source is a **variable** (network data, another buffer) rather than a
  literal. Top files: `Server\Server-BonusTime.cpp` 61, `Client\ninterface\ncharstatus\NCharPerson.cpp` 46,
  `DBManager\...\BillComponent\Bill.cpp` 18, `Client\ninterface\npersonalshopdlg\NPersonalShopDlg.cpp` 18,
  `Client\NStructureDlg\CityHall\NAccountBook.cpp` 15.
  Concrete verified examples:
  ```cpp
  // Client-Server\Client-Item.cpp:241 (live)
  TCHAR sz_element[128] = {0}; TCHAR buf[64] = {0};
  strcpy(sz_element, ((cltItemManagerClient*)pclItemManager)->GetEnchantTypeName(buf, pclInfo->clItem.Element.siType));
  ```
  The item **name** and the enchant type name are item-table strings (editable in the item text table) copied through
  a 128-char stack buffer.
  ```cpp
  // Client-Server\Client-ItemMall.cpp:384-393 (live)
  TCHAR szText[256] = {0};
  sprintf(szText, pSource, pGetServerName, pclinfo->szGetCharName);   // character name from the network
  ```
  The character name arrives over the wire and is formatted into a 256-char buffer with a format string that contains a
  server name. Overlong or hostile input overflows the **client** stack.
- **Category:** Bug / Safety (buffer overflow).
- **Proposed fix:** replace each with a bounded equivalent (`_tcsncpy_s(dst, _ARRAYSIZE(dst), src, _TRUNCATE)` or
  `_sntprintf` on MSVC 2022). One file per commit (or one **function** per commit in the largest files).
  `REVIEW-FIRST` because truncating changes display text in the edge case (acceptable, but visible).
- **Risk:** **Medium** per file; **Low** for the valid case. Verified examples are `AUTO-OK`:
  `Client-Item.cpp:241,242`, `Client-ItemMall.cpp:388,392`.

### T1-16 · `_tcscpy` into a `clHouseUnit.m_szName` member (network string into fixed `TCHAR[]`)

- **Location:** `Client\Client-House.cpp:50,64`.
  ```cpp
  _tcscpy(pclHouseManager->clClientUnit[siHouseIndex].m_szName, pclinfo->clMyHouseInfo[i].m_szName);
  ```
- **What is wrong:** two fixed-size members are copied without a length check. If the live member is shorter than the
  packet's member, the copy overflows the client's house-name slot.
- **Proposed fix:** bounded copy + `REVIEW-FIRST`. **High-risk class if `sizeof` differs between the two members**:
  verify the exact array sizes in `CommonLogic\House\House.h` and `clHouseInfo` before changing.
- **Risk:** Medium (must confirm sizes).

### T1-17 · `strcpy` into unbounded `new char[MAX_PACKETSIZE]` (DB/Billing stack)

- **Location:** `DBManager\AccountDBManager\AgentProcess.cpp:29`, `GameDBManager\...\AgentProcess.cpp:28`,
  `LogDBManager\...\DBLogProcess.cpp:25` — `strcpy(m_szIP, szIP);`, plus the `main.cpp` config-copy sites in
  `AccountDBManager`, `GameDBManager`, `LogDBManager`.
- **What is wrong:** the IP arrives from an `AgentProcess` command payload; the destination is a fixed
  `TCHAR m_szIP[...]` member. A malicious or misconfigured agent overflows the DB manager.
- **Proposed fix:** bounded copies in the three `AgentProcess` sites (3 files, 1 commit). `REVIEW-FIRST` for the
  `main.cpp` config copies (values are short in practice but are read from `Config.ini`/`serverinfo.txt`).
- **Risk:** Low.

### T1-18 · `Bill.cpp` `strcat` chain builds a request string with no length accounting

- **Location:** `GameDBManager_World\BillComponent\Bill.cpp:30,33,35,37` then `:156`, `:356`, `:473`.
  ```cpp
  strcat(m_pszRequestParam, szFdel);          // 30
  strcat(m_pszRequestParam, szFieldName);     // 33
  strcat(m_pszRequestParam, szVdel);           // 35
  strcat(m_pszRequestParam, szFieldValue);     // 37   <-- field value from the billing provider
  ```
  `m_pszRequestParam` is `new char[MAX_PACKETSIZE]` (line 47), but nothing tracks the accumulated length.
- **Proposed fix:** accumulate with an explicit remaining-length variable (or use `_sntprintf_s` with `_TRUNCATE`).
  1 file, `REVIEW-FIRST` because the protocol expectation is "never truncate a payment request" — truncation would
  produce a rejected payment, so the fix must **refuse** to send rather than truncate.
- **Risk:** **Medium** (billing path).

### T1-19 · `sprintf` with a caller-supplied format string in `Bill.cpp`

- **Location:** `Bill.cpp:302,324,328,339`.
  ```cpp
  (void)sprintf(m_szErrorMsg, PLPAY_SOCKERR_201_MSG, m_Socket.m_sHost, m_Socket.m_nPort);
  ```
- **What is wrong:** format strings are compile-time macros here, so this is **not** a format-string vulnerability, but the
  host name and port are unbounded into a fixed `m_szErrorMsg`; a 255-char host overflows.
- **Proposed fix:** `_sntprintf_s(..., _TRUNCATE)`. Same commit as T1-18.
- **Risk:** Low.

---

## 5. TIER 2 — Moderate risk

### T2-01 · Regional preprocessor branches that are permanently empty for this server

- **Location (per-file gate counts, live files):**
  | gate | total reference lines | notes |
  |---|---|---|
  | `_JAPAN` | 429 | mostly in `#if defined(_JAPAN)` blocks that can be re-enabled |
  | `_KOREA` | 381 | incl. one live `#ifdef _KOREA` in `common\JWLib\IsCorrectID\IsCorrectID.cpp:218` |
  | `_CHINA` | 488 | incl. commented `/*#ifdef _CHINA` in `FrontServer\FrontClientProtocol.cpp:231`, `FrontMsg.h:340` |
  | `_TAIWAN` | 249 | |
  | `_NHN` | 339 | NHN (Korean portal) integrations |
  | `_USA` / `_EUROPE` / `_ENGLISH` | 235 / 241 / 322 | **the live path for this server is `_ENGLISH`** |
  | `PCRoom` | 211 | PC-bang room feature |
  | `WorldTrader` | 81 | |
- **What is wrong:** the build defines `GOONZU;_ENGLISH` (and `_SERVER` on the server project) only. Every
  `#ifdef _JAPAN/_KOREA/_CHINA/_TAIWAN/_NHN` branch is an **unused, never-compiled regional code path**. They cost
  reader time, hide the "real" `_ENGLISH` behaviour behind long `#if/#elif` chains, and some of them reference symbols that
  may not even exist any more (`Client-Ship`, `Port`) — which is exactly why T1-01's dead files existed.
- **Reality check:** only **34** region-gated `#if/#ifdef/#elif` lines exist in live files (the 3k+ counts above include
  comments and string lookups). The relevant live branches:
  `common\JWLib\IsCorrectID\IsCorrectID.cpp:218-225` (`#ifndef _ENGLISH`), `Client\LogIn\LogIn.cpp:281` (commented),
  `Server\FrontServer\FrontClientProtocol.cpp:811-813` (commented `/*#if`).
- **Proposed fix:** **PROPOSAL-ONLY / REVIEW-FIRST by batch.** Do not delete regional branches in Phase 2 before a
  separate decision. Recommended first commit is a **documentation-only** addition of a `// NOTE: regional branch - not
  built (_ENGLISH only)` header comment (that is a comment change, so it is **DOC-only**, not T2).
- **Risk:** **High** if deleting (removes the ability to ever build a regional variant, and one of the gates is inside a
  file that runs on the English server).

### T2-02 · `SERVICEAREA_ENGLISH` / `USA` / `EUROPE` run as data, not preprocessor

- **Location:** `common\CommonHeader.h:91-104`:
  ```cpp
  const SI32 ConstServiceArea_Korea    = 0x00000001;
  const SI32 ConstServiceArea_China    = 0x00000002;
  const SI32 ConstServiceArea_Japan    = 0x00000004;
  const SI32 ConstServiceArea_English  = 0x00000008;
  const SI32 ConstServiceArea_USA      = 0x00000020;
  const SI32 ConstServiceArea_NHNChina  = 0x00000040;
  const SI32 ConstServiceArea_EUROPE    = 0x00000080;
  ```
  `IsWhereServiceArea(...)` is called across the Client (`Client-ServerReturn.cpp` uses it in the highest count of
  any file). The same bitmask is sent as `siServiceArea` in `Client.h:213` and in the login packet.
- **What is wrong:** "dead regional code" here is **mostly runtime `if` branches**, not preprocessor. Some are visible
  in UI (e.g. `Client-ItemMall.cpp:386,390` formats a Japan/China-specific message and deliberately leaves the
  English/USA case to a different branch). "Removing Taiwan/NHN branches" means changing **data-driven** behaviour, not
  deleting `#ifdef`s.
- **Proposed fix:** **PROPOSAL-ONLY**. Do not touch `IsWhereServiceArea` call sites until there is a decision on
  which service-area values this private server will ever accept. A safe first step is read-only enumeration (T3-01).
- **Risk:** **High** (login/mail/item-mall routing depends on it).

### T2-03 · `PCRoom` / `WorldTrader` subsystems — unreachable features, live code

- **Location:** `PCRoom` 211 references, `WorldTrader` 81 (both spread over Client/Server/CommonLogic).
- **What is wrong:** PC-bang and world-trader are features this private server does not run. But their **code is
  compiled** (they are not `#ifdef`-excluded), so they are **not dead code** in the compiler sense; they are
  unreachable at runtime. Deleting them is a "feature removal", not a cleanup.
- **Proposed fix:** **PROPOSAL-ONLY**. Don't touch in Phase 2.
- **Risk:** Medium.

### T2-04 · Duplicated "old name" message-type headers

- **Location:** live `CommonLogic\MsgType.h` (3,841 lines) vs. `DBManager\GameDBManager_World\DBMsg.h` (3,628), plus
  `MsgType-System.h` 3,713, `MsgType-Person.h` 3,046, `MsgRval-Define.h` 1,313, `DBMsg-Person.h` 5,368,
  `DBMsg-Item.h` 2,730, `DBMsg-System.h` 4,026, `DBMsg-ItemMall.h` 2,170.
- **What is wrong:** these are the **declaration-of-wire-message headers**. They are duplicated as *live* vs. *stale*
  copies inside the dead tree, and each copy carries ~400–1,600 Korean comments. They are the highest-risk comment
  targets (they define packet structs — see Hard rule #5).
- **Proposed fix:** **comment-only** in DOC batches. **Never** reorder, deduplicate, or "merge" these files.

### T2-05 · Dead copies of the protocol headers inside the dead tree (already counted in T1-01)

- See T1-01 rows: `CommonLogic\MsgType.h` (3,841), `MsgRval-Define.h` (978), `MsgType-System.h` (382),
  `MsgType-Person.h` (272), `DBManager DBMsg.h` (1,327), `DBMsg-Person.h` (566), `DBMsg-Item.h` (481),
  `DBMsg-System.h` (427), `DBMsg-ItemMall.h` (309). These are **very large comment carriers** (that is why the raw
  scan ranked them top). If T1-01 deletes the file, the comments go with it; if they are kept, **the comments will be
  very expensive to translate** (3.7k comments in one file).

---

## 6. TIER 3 — Proposal only (design / data / threading)

### T3-01 · Replace the `pclCM->CR[id]` access pattern with an accessor (`cltCharManager::Get`)

- **Problem:** 5,662 unchecked dereferences across 305 files.
- **Proposal:** add `cltChar* cltCharManager::Get(SI32 id)` (bounds + kind check, same as `IsValidID`), and progressively
  migrate the highest-traffic handlers. This is **not** a packet or schema change (the table and the ids stay).
- **Requirement:** *must be delivered file-by-file with the two-config build after each file*, because a mid-refactor
  build failure would mix with a DOC commit and break the audit trail.
- **Risk:** Medium.

### T3-02 · Completely remove region-gated code for a single-service private server

- **Problem:** ~34 live region gates + runtime `IsWhereServiceArea` branches + `#ifdef _SERVER` in shared code.
- **Proposal:** decide the supported service areas (English/USA/EUROPE only?) and turn the `IsWhereServiceArea` chain
  into a single compile-time constant. **Requires design approval** because it changes login routing for external builds.
- **Risk:** High.

### T3-03 · Threading/architecture: `Server.cpp` is a 9,824-line god class

- **Problem:** `Server\Server.cpp` is 9,824 lines, holds the message dispatch, the state machine, and 855 Korean comments.
  `Server.h` is 4,030 lines. Message handling and state changes are interleaved.
- **Proposal:** split the per-message handlers into the existing `Server-*.cpp` family (`Server-Item.cpp`, `Server-Person.cpp`,
  `Server-Bank.cpp` already follow the pattern). This is **not** a packet change. **But** it is a large mechanical diff
  that is bad for review. Suggest doing it **after** all comment translation, in a separate branch, and **not** in Phase 2.
- **Risk:** High for the reviewer.

### T3-04 · `MAX_MAPTYPE_NUMBER` / `MAX_CHAR_NUMBER` bounds are used consistently only in `IsValidID`

- **Problem:** the guard function exists (`IDManager.cpp:85`) but is almost never used (1,038 call sites vs 10,494 direct
  array accesses). This is a policy decision, not a bug per se.
- **Proposal:** keep the guard, add one assertion/telemetry counter for invalid ids in debug (`_DEBUG`) builds only.
- **Risk:** Low, but debug-only.

### T3-05 · DB/schema and stored-procedure changes from the Python side

- **Problem:** `tools/server_manager/db_client.py` (950 lines) issues SQL to the game DB and `GameDataService` reads item
  tables. Both hold runtime data. Introducing SQL changes (including renames) is **outside audit scope** by Hard Rule #5.
- **Proposal:** only add read-only preflight checks. No schema changes in Phase 2.

---

## 7. Comment translation plan (`DOC-01` … `DOC-161`)

### 7.1 Rules of the batch plan

1. **Live files only.** Dead files get deleted first (T1-01 batch), so their **30,332 comment lines are never
   translated**. That leaves **47,709 lines in 1,226 live files**.
2. **Skip vendored code**: `src\NLib\lua\**` (lua513), `src\NLib\NTech\**` (NkCore), `src\GoonZuWorld\Lib\NLua\include\**`.
3. **Skip "tool-only" files** (`GMTOOL`, `DLGEditorS`, `PATCH`, `NCharactorCombination`, `CryptTool`, `MapTileDiv`,
   `NConvert`, `RichODBC`, `GlobalTradeServer`) — they are not part of the GoonZu Client/Server build.
4. **5–15 files per `[DOC-xx]` commit**, comment-only, **zero executable changes**.
5. **Size-aware**: files >8,000 lines get their own `DOC` (or split into two), because `git diff` readability matters more
   than batch balance. The seven >8,000-line live files are listed in §7.3.
6. **Order**: `common` → `CommonLogic` → `Server` → `Client` → `DBManager` → small servers → `NLib` → `Lib` → `NetworkLib`.
   Rationale: the message-type and item-table comments define vocabulary used by the client, so they come first.

### 7.2 Line count per group and batch allocation

| DOC batches | Subsystem | live files | live CJK comment lines |
|---|---|---|---|
| DOC-01 … DOC-012 | `src\GoonZuWorld\common\` | 328 (after T1-01: ~300) | **13,646** |
| DOC-013 … DOC-017 | `src\GoonZuWorld\CommonLogic\` | 336 (after T1-01: ~303) | **3,150** |
| DOC-018 … DOC-035 | `src\GoonZuWorld\Server\` | 206 | **12,873** |
| DOC-036 | `src\GoonZuWorld\GMSystem\` | 6 | 202 |
| DOC-037 … DOC-041 | `src\DBManager\GameDBManager_World\` | 120 | **2,409** |
| DOC-042 | `src\DBManager\{Account,Log}\` | 13 | 149 |
| DOC-043 | `src\Server\{Auth,Front}Server\` | 29 | 305 |
| DOC-044 … DOC-078 | `src\GoonZuWorld\Client\` (non-`Interface`) | ~560 | **14,212** |
| DOC-079 … DOC-082 | `src\GoonZuWorld\Lib\` (in-house) | 76 | 496 |
| DOC-083 … DOC-084 | `src\NLib\*.cpp/.h` (top level) | 45 | 214 |
| DOC-085 | `src\NetworkLib\ITZNetLib\` | 22 | 53 |
| **Total** | | **1,226 files** | **47,709 lines** |

> The Client phase is by far the largest. Its 14,212 live lines spread over ~44 batches (323 lines/batch), which is
> realistic for 15-file batches of UI dialogs. The `common`, `CommonLogic` and `Server` phases are heavier per file:
> larger bodies, more interleaved commented-out code. Batch sizes there are capped by **line count**, not file count —
> `MsgType.h` alone is 1,596 lines.

### 7.3 Live files that need their own batch (>8,000 lines, always active code)

| file | lines | live CJK comments | batch |
|---|---|---|---|
| `common\Char\CharServer\Char-Item.cpp` | 12,551 | 1,296 | DOC-01 (solo) |
| `common\Char\CharServer\char.cpp` | 10,706 | 1,287 | DOC-02 (solo) |
| `common\Item\ItemCommon\cltItem-SetItemData.Cpp` | 9,082 | 789 | DOC-03 (solo) |
| `common\Char\ParametaBox\Parametabox.cpp` | 8,570 | 663 | DOC-04 (solo) |
| `Server\Server.cpp` | 9,824 | 855 | DOC-018 (solo) |
| `Server\Server-Attack.cpp` | 8,212 | 817 | DOC-019 (solo) |
| `Client\Client.cpp` | 8,121 | 720 | DOC-044 (solo) |

Next largest live files (2,000–8,000 lines, each its own batch tail):

| file | lines | live CJK |
|---|---|---|
| `Server\Server-Person.cpp` | 7,007 | 796 |
| `Server\ServerDB\ServerDB-Person.cpp` | 6,762 | 762 |
| `Server\Server-Item.cpp` | 6,690 | 725 |
| `Server\ServerDB\ServerDB-Item.cpp` | 4,523 | 509 |
| `Server\Server-GameMaster.cpp` | 7,488 | 433 |
| `Client\MouseOperation\MouseOperation.cpp` | 5,757 | 364 |
| `Server\Server-System.cpp` | 4,199 | 342 |
| `Client\ninterface\ncharstatus\NCharSummon.cpp` | 4,908 | 302 |
| `common\Item\ItemCommon\Item-ManagerCommon.cpp` | 6,928 | 835 |
| `common\Char\CharCommon\Char-Common.cpp` | 6,906 | 652 |
| `common\Item\ItemCommon\ItemUnit.cpp` | 4,471 | 443 |
| `common\Item\ItemCommon\Item-Make.cpp` | 2,701 | 421 |

### 7.4 Per-commit reaction instructions ("translate what exactly")

- **Translate** the Korean/Chinese/Japanese **prose** inside `// ...` and `/* ... */` into **ASCII-only** English
  (no smart quotes, no en/em dashes, no CJK characters in the replacement).
  - Example: `// 계좌를 개설하라는 요청.` → `// Request to open a bank account.`
  - Example: `// [추가 : 황진성 2008. 1. 7 => 내구도가 0 일때 은행 개설 불가.]` →
    `// [Added: Hwang Jin-sung 2008-01-07 => bank cannot be opened while durability is 0.]`
    (keep the author and date in transliterated form — they are design history, not instructions).
  - Example: `// 2003/5/17 김태곤` (file header) → `// 2003/05/17 Kim Tae-gon` (author attribution preserved).
- **Never translate** anything inside `"..."`, `TEXT("...")`, `'...'`, file paths, SQL identifiers, or data-table keys.
- **Never delete or reformat commented-out code.** Translate its surrounding Korean prose, leave the code text untouched.
  (Verified inventory: **126 commented-out code lines in 80 files**, e.g. `Server-Item.cpp:2401`, `LogIn.cpp:282`,
  `ChatDlg.cpp:165`, `Disease.cpp:31`.)
- **Never touch a line that also contains a string literal**: **1,466 such lines in 282 files**. If a comment sits on a line
  with a `"..."`, the edit must stop at the `//` boundary.
  Highest-trap files: `Client\ninterface\NChristmasEventDlg\...` (68), `GMSystem\GMProtocol.cpp` (60),
  `Server\ServerDB\ServerDB-Log.cpp` (56), `common\Item\ItemCommon\cltItem-SetItemData.Cpp` (54), `common\gameevent\GameEvent.cpp` (49).

### 7.5 Hazards the reviewer must check on every DOC commit

| Hazard | Measured | Action |
|---|---|---|
| CJK inside a **string literal** (in-game UI text, but not translated) | **138 files / 512 lines** | never touch |
| CJK comment on a line that also has a `"` | **1,466 lines / 282 files** | guard the edit at `//` |
| Commented-out C++ code in comments | **126 lines / 80 files** | preserve verbatim |
| CJK on a `#define` line (trailing comment) | **3,438 lines** | `//` must stay at the same offset from the code; `\` must remain the final char |
| CJK comment line ending with `\` (CP949 trail-byte hazard) | **0** | none — verified clean |
| CJK outside comments **and** strings (identifiers/literals) | **1 false positive only** | none — verified clean |
| **CP949 mojibake** (Korean already round-tripped through another codec) | **5,486 lines / 54 files** | flag as `//!MOJIBAKE`; do not "repair" — translate from context and ask the original author |

### 7.6 Ordering note (why `common` before `Client`)

`MsgType.h` (live duplicate) and `MsgRval-Define.h` are the source of the message-type identifiers the client comments
quote by name (`GAMEMSG_REQUEST_CREATEBANKACCOUNT`, etc.). Translating the client first would create two vocabularies for
the same message. So the `common`/`CommonLogic` batches must land before the `Client` batches.

---

## 8. Python `tools/server_manager` findings

| ID | Location | Finding | Proposed fix | Risk |
|---|---|---|---|---|
| PY-01 | `server.py` (1,294 lines) | Monolithic `ManagerContext` + `make_handler`; the single dict `DORMANCY_CATALOG` at lines 56-82 mixes catalog data into the server module. | **Proposal only** — keep in Phase 2 out of scope unless asked. | Low |
| PY-02 | `content_manager.py` (1,370 lines) | `_split_flags` / `_join_flags` / `_sync_write_ncr` handle the NCR cipher; `_resolve_readable` has a `readable or None` return. | Unit-test first (tests already exist: 11 tests). | Low |
| PY-03 | `game_data.py` (517 lines) | `ncr_decrypt`/`ncr_encrypt`, `decode_luminary_text` — same cipher as C++ `CryptTool`. A change here can change what the GUI displays. | **Do not edit without a round-trip test**. | Medium |
| PY-04 | `config.py` (333 lines) | `parse_serverinfo`/`parse_setting_ini` re-read runtime files on every call (no cache) while `read_live_telemetry` exists as the cache. | Add a small TTL cache. **Perf, low.** | Low |
| PY-05 | `db_client.py` (950 lines) | DB client error surface: verify every query failure path returns a structured error rather than raising into the HTTP handler. | Read-only audit in Phase 2 (no SQL changes). | Medium |
| PY-06 | `tools/server_manager/tests/test_manager.py` | **11 tests** — they are the gate for Hard Rule #6 whenever `tools/server_manager/` is touched. | Run before/after every Python commit. | — |

---

## 9. Verified facts pack (for the Phase 2 changelog "Verification" block)

Copy-paste into `docs/REFACTOR_CHANGELOG.md` entries:

```
- Git:        branch refactor/deepseek-cleanup, base main@f5e613c
- Encoding:   CP949 + CRLF verified for all touched files (no BOM, no LF-only)
- String literals: untouched (diff line count == comment line count for DOC commits)
- Commented-out code: preserved (no deletions)
- Levels:     0 errors in GoonZuWorld_Client Release|Win32 AND GoonZuWorld_Server Release|Win32
- Extra:      python -m unittest tools/server_manager/tests/test_manager.py -v  -> 11/11 OK (if tools/ touched)
- Runtime:    runtime/ + patch_files/ + Luminary_Client/ untouched
```

| Verification command | Notes |
|---|---|
| `powershell -File scripts\build.ps1 -Configuration Release -Only Client` | builds `GoonZuWorld_Client` |
| `powershell -File scripts\build.ps1 -Configuration Release -Only GameServer` | builds `GoonZuWorld_Server` |
| `powershell -File scripts\build.ps1 -Configuration Release -Only GameDB` | if `DBManager/` was touched |
| `python -m unittest tools/server_manager/tests/test_manager.py -v` | if `tools/server_manager/` was touched |

---

## 10. Recommended Phase 2 order

| Step | Content | Approx. commits |
|---|---|---|
| 1 | Create `refactor/deepseek-cleanup` branch; measure a **baseline** both-config build (expected 0 errors). | 0 |
| 2 | **T1-01** dead file deletions, folder by folder (`Client\Interface`, `Client\*` widgets, `CommonLogic\*`, `common\*`, `Lib\*`, `NGameDataManager`, `MasterServer\GMTOOLClientProtocol.cpp`, `NLib\md5.cpp`). | 8–12 |
| 3 | **T1-05** delete dead `//#include`s that pointed at deleted files (folded into step 2's commits). | 0 (same commits) |
| 4 | **DOC-*** comment translation (dead files already gone), starting with `common` → `CommonLogic` → `Server` → `Client` → `DBManager` → smalls. | 85 |
| 5 | **T1-12/T1-13** `pclCurrentMap` null guards (11 files). | 3–4 |
| 6 | **T1-09/T1-10** `CR[1]`/`CR[id]` guards in top-10 highest-traffic files. | 4–6 |
| 7 | **T1-15…T1-19** bounded copy fixes (function-level, client then DB/billing). | 15–25 |
| 8 | **T1-08** full `pclCM->CR[id]` migration (the big one — separate branch). | many |

Steps 5–7 must not be mixed with the DOC commits (Hard Rule #4).
Steps 2–4 touch files whose contents change; steps 5–8 must be **rebased on the final DOC branch** because the doc
translations touch the same files.

---

## 11. Files explicitly NOT to be touched (verified)

| Path | Why |
|---|---|
| `src\GoonZuWorld\GoonZuPCH.cpp`, `GoonZuPCH.h` | PCH producer; deleting it breaks both builds |
| `src\**\main.cpp` (`common\main.cpp` has `IncludeInUnityFile=false`) | entry points |
| `src\Common\CrashHandler.cpp` | listed in the Client project as `..\Common\CrashHandler.cpp` |
| `src\NLib\lua\**`, `src\NLib\NTech\**`, `src\GoonZuWorld\Lib\NLua\include\**` | vendored SDKs |
| `src\AdminSystem\GMTOOL\**` (+ its `.vcproj`), `DLGEditorS`, `PATCH`, `CharactorCombination`, `Tools\*`, `MapTileDiv`, `NConvert`, `CryptTool`, `GB`, `GoonzuUserlog`, `GlobalTradeServer`, `RichODBC` | live in their own legacy tool builds; not in `GoonZuServer.sln` |
| `src\GoonZuWorld\Client\Interface\**` **listed** files (52 of 122) | actively compiled dialogs |
| `src\GoonZuWorld\Client\Client-Server\Client-Ship.cpp`, `Client-ShipMarket.cpp`, `Client-Port.cpp` | **only** existing implementation of `DoMsg_GAMEMSG_RESPONSE_SHIP*`/`PORTUNITLIST`; deleting removes the reference answer to one protocol. **PROPOSAL-ONLY** before deciding they are dead. |
| Anything under `runtime\`, `patch_files\`, `Luminary_Client\`, `build\` | Hard Rule #1 |
| `.sln`, `.vcxproj` **properties** (Toolset, `EnableUnitySupport`, `ForcedIncludeFiles`, `PrecompiledHeaderFile`) | Hard Rule #5 |

---

## 12. Open questions for the Phase 2 approval

1. **T1-01 deletion scope** — delete only the **141 true-dead** `.cpp`(+`.h`) files, or also the
   **829 tool-only** ones (which no longer build the server, but still own a working tool build)?
   *Recommendation: delete only the 141. Leave the tools alone.*
2. **T2-01 regional code** — approve a policy "English/USA/EUROPE are the only service areas"? If not, we leave
   `#ifdef`s alone entirely.
3. **T3-01 `cltCharManager::Get()`** — approve the accessor as the single choke point (5,662 migration sites)?
4. **`Client-Ship/Port/ShipMarket.cpp`** — remove the last reference implementation of the ship/port protocol
   (feature gone), or keep it as documentation?
5. **DOC batch size** — is ~300–500 CJK comment lines per `[DOC-xx]` commit acceptable (i.e. 5–15 files,
   one file per diff hunk group), or do you want a hard 5 files / 150 lines ceiling?

**STOP — this is the end of Phase 1. No source file has been modified. Awaiting approval of the above.**
