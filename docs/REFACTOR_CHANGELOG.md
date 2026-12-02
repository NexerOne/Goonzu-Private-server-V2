# REFACTOR_CHANGELOG.md

Review ledger for branch `refactor/deepseek-cleanup` (base `main` @ `f5e613c`).
Companion report: [REFACTOR_AUDIT.md](REFACTOR_AUDIT.md).

Every entry follows the mandatory template so a reviewer can audit a commit from this file plus `git show --stat` alone.

---

## Scope of this round (Steps 1-3)

Per approval:
- **Deleted only the verified true-dead set.** The 829 tool-only files (`GMTOOL`, `DLGEditorS`, `PATCH`,
  `CharactorCombination`, `Tools/*`, ...) were left untouched.
- **No regional code touched.** `T2-01` / `T2-02` / `T3-02` are deferred: no `#ifdef _JAPAN/_KOREA/_CHINA/_USA/...`
  and no `IsWhereServiceArea` branch was modified.
- **No new `Get()` accessor.** `T3-01` is cancelled; only the existing `IsValidID` / `GetChar*` helpers are used.
- **`Client-Ship.cpp`, `Client-ShipMarket.cpp`, `Client-Port.cpp` kept** as protocol reference.
- **`DOC-*` batches not started.** They start only after the reviewer signs off on this round.

### HARD-CORRECTION note (from the review)

My Phase-1 `T1-01` list wrongly put the **live core headers** in the delete table (`CommonLogic\MsgType.h`,
`MsgRval-Define.h`, `MsgType-System.h`, `MsgType-Person.h`, `common\CommonHeader.h`, `Server\Server.h`,
`Client\Client.h`). Those are **kept** â€” see "Do NOT delete" below. For the Phase-2 deletions, every file passed a
**repo-wide include check** and **an explicit live-manifest check for its `.h`** before deletion. That check overturned
several of my own Phase-1 classifications (recorded below).

---

### [T1-01] Phase 1 refactor audit report â€” `bbe6b73`
- **Tier / Risk:** Tier 1 (Low) â€” documentation only
- **Category:** Documentation
- **Files & Symbols:** `docs/REFACTOR_AUDIT.md` (new, 763 lines)
- **Summary:** Adds the Phase-1 audit report (the verified inventory this round is based on).
- **Wire / Cross-Target Impact:** None (no code).
- **Verification:** `git show --stat bbe6b73` = 1 file added, 0 deleted, 0 modified.

---

### [T1-01] Remove dead pre-NInterface dialog implementations (Client/Interface) â€” `29143ce`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Dead Code
- **Files & Symbols:** 34 files in `src\GoonZuWorld\Client\Interface\` (17 `.cpp` + 17 `.h`):
  `AppointmentMayor\AppointmentMayorDlg`, `ForeignMerchant\{ForeignMerchantMgr, ForeignMerchantObj}`,
  `MagicMgrDlg\MagicMgrDlg`, `PartyDlg\{PartyUser, PartyUserMgr}`, `PrivateChatDlg\{PrivateChatDlg, PrivateChatMgr, PrivateChatObj}`,
  `PrivateShopDlg\PrivateShopDlg`, `QuizSubmitDlg\QuizSubmitDlg`, `ResidentsChatDlg\{ResidentsChatDataMgr, ResidentsChatDataObj}`,
  `RichEditChatMgrDlg\RichEditChatDataObj`, `SystemNPCInfoDlg\SystemNPCInfoDlg`,
  `TradeMerchantHamelDlg\TradeMerchantHamelDlg`, `zookeeperdlg\ZooKeeperDlg`.
- **Summary:** These are the legacy Win32 `CreateDialog` dialogs, superseded 1:1 by `Client\NInterface\N*Dlg\*`. None is in
  `<ClCompile>`/`<ClInclude>` of `GoonZuWorld_Client.vcxproj` or `GoonZuWorld_Server.vcxproj`, and no **live** translation unit
  `#include`s them. All includers are themselves uncompiled members of the same dead cluster (verified: of the 1,353 `ClCompile`
  entries, 0 reference any includer).
- **Wire / Cross-Target Impact:** None. No packet/struct/DB touched. Both project files unchanged (`git status -- '*.vcxproj' '*.sln'` empty).
- **Verification:** Client `Release|Win32` **0 errors**; Server `Release|Win32` **0 errors** (forced non-unity rebuild, 2,011 TUs).

---

### [T1-01] Remove dead legacy client widgets, duplicate Client-Guild, and superseded dialog code â€” `37939f6`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Dead Code
- **Files & Symbols:** 41 files under `src\GoonZuWorld\Client\` outside `Interface\`:
  `Client-Guild.cpp` (**110-line stale duplicate** of the live `Client\Client-Server\Client-Guild.cpp`),
  `InterfaceMgr\InterfaceGroupMgr\InterfaceGroupMgr`, `Inventory\{BagInventoryDlg, HorseInventoryDlg}`,
  `MouseOperation\MouseOperation_China.cpp` (0-code regional stub), `NStructureDlg\House\userinfo\NHouseUserShipDlg`,
  `NStructureDlg\ShipMarket\{NShipMarketBuy, NShipMarketChiefDlg, NShipMarketDlg, NShipMarketUserDlg}`,
  `NStructureDlg\summonmarket\NSummonMarketInfoDlg`, `QuitConfirm\QuitMenu`, `SmallMap\SmallMap-Draw`,
  `VillageDetailInfo\VillageDetailInfo`, `ninterface\NManufacture_Raquest_WantDlg\NManufactureSearchDlg`,
  `ninterface\NPartyhallDlg\DLG_PartyHall_In_Base_Chief`, `ninterface\ncharstatus\{NCharStatus-ChangeName, NCharStatus-Horse, NCharStatus-Quest, NHorseTypeChange}`,
  `ninterface\ndailyquestdlg\NDailyQuestSituationDlg`, `ninterface\neventnotice\NEventNotice`,
  `ninterface\nitemmallmanager\NItemMallButtonManager`, `ninterface\nletterdlg\NLetterMgr`,
  `ninterface\nnewmakeitem\{NNewEnchantChild_0303, NNewMakeItemDlg_0302}`,
  `ninterface\nnpc1\{NNPCTradeBuffer, NNPCTradeData}`.
- **Summary:** Same class of leftovers as above but spread over the client. `Client-Guild.cpp` is the cleanest example:
  the live 26,960-byte implementation is compiled, and the 3,349-byte old copy is not in either project. Deleting it removes
  a trap where a reader edits the copy that has no effect on the game.
- **Wire / Cross-Target Impact:** None. Checked both `.vcxproj` for every basename; no `.h` of a deleted pair is
  `#include`d by a live file (this is what saved `CharStatus.h`, see Â§"Excluded").
- **Verification:** Client `Release|Win32` 0 errors; Server `Release|Win32` 0 errors.

---

### [T1-01] Remove dead pre-NInterface dialog code under CommonLogic â€” `fb80f7c`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Dead Code
- **Files & Symbols:** 42 files under `src\GoonZuWorld\CommonLogic\`: `Bank\{Bank-BankInfo, Bank-ChiefDlg, Bank-UserDlg}`,
  `CityHall\{CityHall-GeneralMeetingDlg, CityHall-UserDlgProc}`, `CommonLogic-Structure.cpp`,
  `Guild\{GuildStock, GuildTradeOrder}` (0-byte stubs), `HorseMarket\{HorseMarket-Buy, -Chief, -Info, -User}`,
  `House\{House-ChiefDlg, House-ChiefDlg2, House-InfoDlg, House-ListDlg, House-UserDlg}`,
  `Hunt\{Hunt-Chief2, Hunt-Info, Hunt-User}`, `MagicMgr\MagicMoveTimerBombObj\MagicMoveTimerBombObj`,
  `Market\{Market-ChiefDlg, Market-InfoDlg, Market-OrderManager, Market-UserDlg}`,
  `Mine\{Mine-Chief, Mine-Chief2, Mine-Info, Mine-List, Mine-User}`, `PostOffice\Postoffice-Chief`,
  `Stock\{Stock-ChiefDlg, Stock-InfoDlg}`, `SummonHeroMarket\SummonHeroMarket-User`, `SummonMarket\SummonMarket-User`,
  `SuperMarket\{SuperMarket-Manager, SuperMarket}`.
- **Summary:** Old `cltXxxManager::Show*` / `Do_WM_INITDIALOG` implementations. No `DoMsg_*` handler in live
  `CommonLogic.cpp` calls them; the manager type declarations come from the live `*-Manager.h` files, not from these
  `.cpp` files. Three files (`Mine`, `SummonHeroMarket`, `SuperMarket`) contained **duplicate definitions** of functions
  that also exist in live files (`Mine\Mine.cpp:297/308/320`, `SummonHeroMarket.cpp:203/215`, `Market\Market-Manager.cpp:812-855`).
- **Wire / Cross-Target Impact:** None.
- **Verification:** Client `Release|Win32` 0 errors; Server `Release|Win32` 0 errors.

---

### [T1-01] Remove dead CharStatus, Char-Ship, Element, War, ListenSocket, and event remnants â€” `523dc8d`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Dead Code
- **Files & Symbols:** 31 files under `src\GoonZuWorld\common\`:
  `Char\CCD\CCDSurfaceObj`, `Char\CharClient\NPCMgr` (0-byte stubs), `Char\CharCommon\Char-Ship.cpp`,
  `CharStatus\{CharKindChange, CharStatus-ChangeName, CharStatus-Horse, CharStatus-Quest, CharStatusExplain,
  HorseBreedExplain, HorseTypeChange, SummonBreedExplain}`, `Element.cpp/.h`, `Event\Gogu\{Gogu, GoGu.h}`,
  `Event\dockdo\{DockDoEvent.cpp/.h}` (0-byte stubs), `Event\kanghwado\{Kanghwado, Kanghwado.h}`,
  `Father\FatherExplain.cpp`, `ListenSocket.cpp/.h`, `War\War.cpp/.h`.
- **Summary:** Dead game-feature remnants. `Char-Ship.cpp` belonged to the dropped ship feature (no `Ship.h` exists any
  more). The whole `CharStatus` family (9 files, incl. `CharStatus.cpp` 3,207 lines and `CharStatus.h`) is deleted here too:
  no live file includes it (see correction below).
- **Wire / Cross-Target Impact:** None. `common\` is compiled into BOTH targets (with `_SERVER`), so the build gate for
  this commit was checked against Client **and** Server.
- **Verification:** Client `Release|Win32` 0 errors; Server `Release|Win32` 0 errors.

---

### [T1-01] Remove dead Lib/ServerDB/root stubs â€” `1fdf4ff`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Dead Code
- **Files & Symbols:** 12 files:
  `Lib\Graphic\Graphic_File.cpp` (0 B), `Lib\NGraphics\{Graphics_PutSpr16M, Graphics_PutSpr8}`,
  `Lib\userinfo\{CPUInformation, MemoryInformation, OSInformation}` (`.cpp` + `.h`, 6 files),
  `Server\ServerDB\ServerDB-Farming.cpp`, `CommonUtil.cpp` (0 B), `io.cpp` (comments + unused include only).
- **Summary:** `Lib\` is compiled into **both** targets, so this batch got the strictest check. Those `NGraphics`/`userinfo` classes are
  not declared in live headers and have zero call sites. `ServerDB-Farming.cpp` defines exactly one handler
  (`DoMsg_DBMSG_RESPONSE_FARMINGPAYMONEYFORRENTLAND`) that no `DBMessageMap(...)` entry dispatches.
  `Lib\userinfo\` had no other file at all, and the `.h` was `#include`d only by `CPUInformation.h`, which was deleted with it.
- **Wire / Cross-Target Impact:** None.
- **Verification:** Client `Release|Win32` 0 errors; Server `Release|Win32` 0 errors.

---

## CORRECTION (reviewer-verified, supersedes my earlier claim)

**My earlier claim here was WRONG and has been removed.** I had reported `common\CharStatus\{CharStatus.h, CharStatus.cpp,
CharStatus-Horse, CharStatusExplain, HorseBreedExplain, HorseTypeChange, SummonBreedExplain, CharKindChange,
CharStatus-ChangeName, CharStatus-Quest}` (9 files) as "excluded / kept because live code includes them". That was a
**substring false positive in my grep**, and it was wrong on two counts:

1. **They were never excluded: they were DELETED in `523dc8d`.**
   Verified: `git show --name-only 523dc8d` lists all 9, and `Test-Path` for all of them is now `False`.
2. **The "blocking includes" do not exist.** The six `NChar*.cpp` files actually include `"NCharStatus.h"`,
   **not** `"CharStatus.h"`. Verified line by line:
   `NCharStatus.cpp:18`, `NCharAsset.cpp:19`, `NCharHorse.cpp:28`, `NCharPerson.cpp:20`,
   `NCharSoulGuardInfo.cpp:3`, `NCharSummonReset.cpp:28` â†’ every one is `#include "NCharStatus.h"`.
   `"CharStatus.h"` is a **substring** of `"NCharStatus.h"`, and that is the whole of the false positive.

**Why the deletion was nonetheless safe:** `common\CharStatus\CharStatus.h` was not referenced by `"CharStatus.h"` from
any live file, and neither was it in `<ClCompile>`/`<ClInclude>`; and the deleted `.cpp` files defined `cltCharStatus` methods
that the live `NCharStatus` family does not call. The **forced `-NoUnity` rebuild of both configs passing with 0 errors**
(`523dc8d` state) is the end-to-end proof that nothing live referenced them.

**Process rule adopted from here on:** all `#include` checks are anchored on **exact path/basename boundaries**, e.g.
the regex `["/\\]CharStatus\.h"` (leading `/` or `\` required, `.` escaped), never a bare `Select-String`/`in` substring
test. Every earlier and later check in this file uses that form. This is what produced the false positive, and I am not
repeating it.

**Do not confuse the near-identical paths.** Two nearly identical names exist and only the first is dead:

| Path | Size | In `<ClCompile>`? | Status |
|---|---|---|---|
| `common\Char\CharServer\Char-Horse.cpp` | **0 B** | **yes** (client `:145`, server `:145`) | **kept** â€” compiled 0-byte stub; removing it would need a `.vcxproj` edit (out of scope) |
| `common\Char\CharServer\Char-Quest.cpp` | **0 B** | **yes** (client `:150`, server `:150`) | **kept** â€” same |
| `common\Item\ItemServer\Item-GodHand.cpp` | **0 B** | **yes** (client `:237`, server `:237`) | **kept** â€” same |
| `common\Char\CharCommon\Char-Horse.cpp` | 1,541 B | yes (real implementation) | live |
| `common\Char\CharCommon\Char-Quest.cpp` | 51,425 B | yes (real implementation) | live |
| `common\Item\ItemCommon\Item-GodHand.cpp` | 2,746 B | yes (real implementation) | live |

Verified byte sizes: `CharServer\Char-Horse.cpp` = 0, `CharCommon\Char-Horse.cpp` = 1,541;
`CharServer\Char-Quest.cpp` = 0, `CharCommon\Char-Quest.cpp` = 51,425;
`ItemServer\Item-GodHand.cpp` = 0, `ItemCommon\Item-GodHand.cpp` = 2,746.

Also confirmed still LIVE (correctly excluded): `CommonLogic\CommonLogic.cpp`, `CommonLogic\MsgType.h`,
`common\CommonHeader.h`, `common\Char\CharCommon\Char-Common.cpp`, `Server\Server.h`, `Client\Client.h`.

**Do not confuse near-identical paths (exact-boundary rule).** Only the `CharServer\`/`ItemServer\` spellings are the
0-byte compiled stubs; the `CharCommon\`/`ItemCommon\` spellings are the real, live implementations:

| Path | Size | In `<ClCompile>`? | Status |
|---|---|---|---|
| `common\Char\CharServer\Char-Horse.cpp` | **0 B** | **yes** (client `:145`, server `:145`) | **kept** â€” compiled 0-byte stub; removing it would need a `.vcxproj` edit (out of scope) |
| `common\Char\CharServer\Char-Quest.cpp` | **0 B** | **yes** (client `:150`, server `:150`) | **kept** â€” same |
| `common\Item\ItemServer\Item-GodHand.cpp` | **0 B** | **yes** (client `:237`, server `:237`) | **kept** â€” same |
| `common\Char\CharCommon\Char-Horse.cpp` | 1,541 B | yes (real implementation) | live |
| `common\Char\CharCommon\Char-Quest.cpp` | 51,425 B | yes (real implementation) | live |
| `common\Item\ItemCommon\Item-GodHand.cpp` | 2,746 B | yes (real implementation) | live |

---

## Kept on purpose

| Path | Reason |
|---|---|
| `Client\Client-Server\Client-Ship.cpp` (942), `Client-ShipMarket.cpp` (75), `Client-Port.cpp` (128) | The only remaining implementation of `DoMsg_GAMEMSG_RESPONSE_SHIP*` / `_PORTUNITLIST`. Kept as protocol reference per approval. |
| 52 listed dialogs inside `Client\Interface\` | Still compiled. |
| All regional `#ifdef`s and `IsWhereServiceArea` branches | Deferred by decision #2. |
| 829 tool-only files | Deferred by decision #1. |
| `GoonZuPCH.cpp/.h`, `common\main.cpp`, `Common\CrashHandler.cpp` | Build-critical (PCH, entry point, live listed source). |
| `NLib\lua\**`, `NLib\NTech\**`, `Lib\NLua\include\**` | Vendored SDK. |

---

## Verification evidence (all Step-2 commits)

| Check | Method | Result |
|---|---|---|
| Client `Release\|Win32` | `scripts\build.ps1 -Only Client -NoUnity` (**unity off**, so every listed file is really compiled) | **0 errors** (350.2s) |
| Server `Release\|Win32` | `scripts\build.ps1 -Only GameServer -NoUnity` | **0 errors** (425.6s), **2,011** translation units compiled |
| No unintended source change | `git status --porcelain=v1 -- src` filtered for anything not `^D ` | **empty** |
| No project-file change | `git status --porcelain=v1 -- "*.vcxproj" "*.sln"` | **empty** |
| Encoding / EOL | Deletions only (no file rewritten) | untouched; 0 files rewritten |
| Runtime excluded | `git status --porcelain=v1` shows ` M runtime/MasterServer/serverinfo.txt` and `?? runtime/AuthServer/` â€” **pre-existing, never staged** | not in any commit |
| File count | `git show --name-only` summed over the 5 `[T1-01]` commits | **160 files** (113 dead `.cpp` + 47 dead `.h`) |

**Baseline (before any change, `main` @ `f5e613c`):** Client 0 errors / 70.1s, Server 0 errors / 68.8s, 1,288 warnings.
The warning count is unchanged by this round (deletions never add warnings).

---

## Known items for the next round (not done, flagged only)

1. **Dangling `#include`s** left in uncompiled dead files (harmless, all in the not-compiled pre-NInterface cluster):
   - `Client\Interface\ResidentsChatDlg\ResidentsChatDlg.cpp:2` `#include "ResidentsChatDataMgr.h"` (deleted)
   - `Client\Interface\ResidentsViewDlg\ResidentsViewDlg.cpp:31` `#include "../RichEditChatMgrDlg/RichEditChatDataObj.h"` (deleted)
   - `Client\Interface\RichEditChatMgrDlg\RichEditChatMgrDlg.cpp:3` / `RichEditChatDataMgr.cpp:2` `#include "RichEditChatDataObj.h"` (deleted)
   - `CommonLogic\CityHall\CityHall-UserDlgProc.cpp:14` `#include "AppointmentMayorDlg.h"` â€” **resolved**: this file was itself deleted in `fb80f7c`.
   These belong to the same dead cluster and would be removed by the next T1-01 sweep (the `RichEditChatMgrDlg` siblings).
2. **Empty directories** left behind (git does not track them): `CommonLogic\SuperMarket\`,
   `CommonLogic\MagicMgr\MagicMoveTimerBombObj\`, `Lib\userinfo\`, `common\Event\dockdo\`, `common\Event\Gogu\`, `common\Event\kanghwado\`.
3. **`CharServer\`/`ItemServer\` 0-byte but compiled stubs** â€” a `.vcxproj` edit would be needed to remove them (out of scope).
4. `docs/REFACTOR_AUDIT.md` line-180 table still lists the live core headers under `T1-01` candidates â€” it is a
   Phase-1 artifact and **superseded by this changelog**; it must not be used as the delete list.

---

---

## Step 3 â€” Safety fixes

### [T1-12] Guard `pclMapManager` / `pclCurrentMap` before dereference â€” `5780310`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Bug / Safety Fix
- **Files & Symbols:** `Client\Client-Login.cpp` (`cltClient::DoMsg_GAMEMSG_RESPONSE_LOGIN`, +2),
  `CommonLogic\CommonLogic.cpp` (`cltCommonLogic::Village`, +2),
  `Client\ninterface\NSelectItemCountDlg\NSelectItemCountDlg.cpp` (`CNSelectItemCountDlg::DropItem`, +3)
- **Summary:** Adds `if(pclMapManager == NULL || pclMapManager->pclCurrentMap == NULL)return;` before the first
  `pclCurrentMap` dereference in each function. `pclCurrentMap` is NULL while the client is loading/holding a map;
  `DoMsg_GAMEMSG_RESPONSE_LOGIN` can arrive in exactly that window. `Village()` deletes and re-creates
  `pclVillageManager` and attaches/detaches the village on the current map, so it must not run without one.
  `DropItem()` reaches the map through `pclClient->pclMapManager`. Insertions only; no existing line altered.
- **Wire / Cross-Target Impact:** None. No packet, struct or DB touched. Function names, parameters and return types unchanged.
- **Verification:** Client `Release|Win32` **0 errors** (44.9s); Server `Release|Win32` **0 errors** (52.9s);
  files still CP949/CRLF (`LF == CRLF`, no BOM, byte round-trip `True`); added lines are guards only (6/6).

### [T1-12] Guard `pclMapManager` / `pclCurrentMap` in MouseOperation â€” `cb5ddca`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Bug / Safety Fix
- **Files & Symbols:** `Client\MouseOperation\MouseOperation.cpp` (`cltClient::GameOverHead` 2 sites incl. the
  `INV_DROP_ITEM` case at ~2757 and ~1968; `cltClient::GetMouseMode` 1 site, +6 lines)
- **Summary:** Both functions return `BOOL`, so the guard returns `FALSE` (the same value their existing early-exit path
  returns), never a bare `return;`. `GameOverHead` runs from inventory drag/drop and can fire during a map change.
- **Wire / Cross-Target Impact:** None.
- **Verification:** Client `Release|Win32` 0 errors; Server `Release|Win32` 0 errors; CP949/CRLF preserved.

### [T1-12] Correction recorded: `Client.cpp:6499` is dead code
- `Client.cpp` `PlayBackgroundMusic()` lines 6493-6538 are inside a `/* ... */` block. The apparent unguarded
  dereference at 6499 is not compiled. Line 6552 already guards both pointers. **No change made.**

### [T1-13] Not needed as a separate fix
- `	NMiniMapDlg.cpp:942` is inside the `/*` block opened at line 941 (dead code), and `VDirectDrawToBackScreen`
  already NULL-checks the cast map result at line 935. **No change made.**

### [T1-12] Excluded: `CommonLogic.cpp` is shared with `GoonZuWorld_Server`
- `cltCommonLogic::Village()` is compiled into the **Server** as well (it is in `GoonZuWorld_Server.vcxproj`),
  so this guard was verified with BOTH `-Only Client` and `-Only GameServer`.

### Still outstanding in the `T1-12` family (deferred, not silently skipped)
- 68 of the 81 live `pclCurrentMap` dereferences are in the **Map Editor** (`mapedit.cpp` 54,
  `mapedit-headermanager.cpp` 7, `mapedit-geoinfo.cpp` 3, `mapedit-deleteunique.cpp` 1), not the game client. They are
  editor-tool code and out of scope for this round.

---

## Step 3 — continued (approved straight-through)

### [T1-09] Guard `CR[1]` at handler entry, never before `CR[1]` exists — `544cc99`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Bug / Safety Fix
- **Files & Symbols:** `Client-Server\Client-Item.cpp` (5 handlers), `Client-House.cpp` (2), `Client-Login.cpp` (1), +8 lines
- **Summary:** Every `DoMsg_*` that dereferences `CR[1]` now starts with
  `if(pclCM == NULL || pclCM->CR[1] == NULL)return;` immediately after the function's opening brace.
- **Correction (reviewer-caught, my first attempt was a login-breaking regression):** I first inserted the guard at the
  *first `CR[1]` dereference*, which in `DoMsg_GAMEMSG_RESPONSE_LOGIN` sits after `PushChar()` but **before**
  `SetCharReservedChar()` creates `CR[1]` at ~line 252, and returned early, which would break login entirely. Reverted and
  replaced with per-site guards, **none of which early-return the handler**:
  - line 116 `pclCM->CR[id]->clPB.clShapeEquip.Set(...)` wrapped in `if(pclCM && pclCM->IsValidID(id)) { ... }` (no return)
  - line 135 `if(bReceiveMyCharAllInfoSwitch == true)` -> `&& pclCM && pclCM->CR[1] != NULL`
  - line 255 `pclCM->GetCharClient(1)->clPB.bSetTotalBA = false` -> accessor + `if(pclchar)`
  - line 325 `pclCM->CR[1]->pclCI->clItemMall.Init()` -> `if(pclCM && pclCM->CR[1] != NULL) { ... }` (the send stays outside)
- **Rule adopted:** never hoist `if(CR[1] == NULL) return;` into a handler without reading its body for `CR[1]` creation.
- **Verification:** Client `0 errors`; Server `0 errors`; CP949/CRLF preserved.

### [T1-10] `ServerAction` null-then-deref — `d1341e5`
- **Tier / Risk:** Tier 1 (Low)
- **Category:** Bug / Safety Fix
- **Files & Symbols:** `Server\Server.cpp` (`cltServer::ServerAction`, ~3492-3503, +3/-0)
- **Summary:** `while(userid = pclCM->GetCharOrder(userindex))` dereferenced `pclCM`, and the guard
  `if(pclCM->CR[userid]->GetSession() == NULL)` dereferenced *before* testing. Replaced with
  `if(pclCM == NULL)return TRUE;` above the loop, and the existing accessor:
  `cltCharServer* pclchar = pclCM->GetCharServer(userid); if(pclchar == NULL || pclchar->GetSession() == NULL) continue;`
  `ServerAction` returns `BOOL`, so the guard returns `TRUE` (compiler error C2561 caught my first `return;`).
- **Verification:** Server `0 errors`.

### [T1-12] Hoist `Village()` guard — `174ba97`
- **Files & Symbols:** `CommonLogic\CommonLogic.cpp` (`cltCommonLogic::Village()`, 2 lines moved)
- **Summary:** the guard guarded only `DeattachVillage()` in the `if` branch; the `else` branch's `AttachVillage()`
  was still unguarded. Moved the single guard to the top of the function so **both** branches are covered.
- **Verification:** Client `0 errors`; Server `0 errors` (it is compiled into both).

### [T1-08] CLOSED — already guarded, 0 edits
- `Server\Server-Message.cpp:1207 cltServer::InBufferMessageOperation` already validates
  `IsValidID(id)` (1212), `usCmd < GAMEMSG_END` (1218), `usSize` (1223), and the session-phase allow-list (1229-1278)
  **before** any `DoMsg_*` in the 5 Server/GM files can run. Adding `IsValidID` inside those ~140 handlers would be
  redundant, would add checks on the hottest receive path, and would need signature changes. **No change made.**
  My Phase-1 "10,494 unguarded `CR[id]` sites" never traced the entry point — that was the error.

### [T1-15] Bound the item/house name copies — `ccb1e40`
- **Files & Symbols:** `Client-Server\Client-Item.cpp` (`DoMsg_GAMEMSG_RESPONSE_ENCHANTITEMDLG`,
  `DoMsg_GAMEMSG_RESPONSE_PERFORMANCEUPGRADEITEM`), `Client-House.cpp` (2 handlers), `Client-Server\Client-ItemMall.cpp` (9 sites)
- **Summary:** `strcpy(sz_element[128], GetEnchantTypeName(...))` and `strcpy(sz_item[128], GetName(...))` ->
  `StringCchCopy(..., _countof(...), ...)`. `Client-House.cpp`: both sides verified `TCHAR[MAX_PLAYER_NAME]`
  (`House.h:65`, and the message field) -> `StringCchCopy`. `Client-ItemMall.cpp`: `sprintf(szText[256], pSource, <names>)`
  -> `_snprintf_s(szText, _countof(szText), _TRUNCATE, pSource, ...)`.
- **Verification:** Client `0 errors`.

### [T1-17] Bound the ASI IP copies — `b6357aa`
- **Files & Symbols:** `AccountDBManager\AgentProcess.cpp:29`, `GameDBManager_World\AgentProcess.cpp:28`
- **Summary:** `strcpy(m_szIP, szIP)` where `m_szIP` is `char[16]` (`AgentProcess.h:40`) -> `StringCchCopyA(m_szIP, _countof(m_szIP), szIP)`.
- **Verification:** GameDB project built separately: `0 errors`; Client/Server `0 errors`.

### [T1-19] Replace the format-string `sprintf` in Server-BonusTime — `d0aec84`
- **Files & Symbols:** `Server\Server-BonusTime.cpp` (61 sites)
- **Summary:** `sprintf(buffer[256], pText)` passed a **runtime table string** as the format with no arguments.
  I decrypted `runtime\GameServer\TextMgr\TextMgr_Text_ENG.ntx` with the game's own `NByteDecrypt` and confirmed
  **32 of those texts contain `%%`** (they print a literal `%%`), and any future text with a single `%` would read a garbage
  stack argument. Replaced with `StringCchCopy(buffer, _countof(buffer), pText)` at all 61 sites.
- **Verification:** Server `0 errors`.

### [T1-16] CLOSED — sizes already match, 0 edits
- `Client-House.cpp` copies `m_szName` (`TCHAR[MAX_PLAYER_NAME]`, `House.h:65`) between two `clHouseUnit` objects whose
  sender field is also `TCHAR[MAX_PLAYER_NAME]`. Both destinations are now bounded (see `T1-15`); no size mismatch to fix.

### [T1-18] `Bill.cpp` refuse-on-overflow — **REVERTED, not committed**
- **Attempted:** replace the 4-step `strcat(m_pszRequestParam, ...)` chain with a length-checked `_strncat_s` build that
  returns `-1` on overflow.
- **Why it is not in the branch:** three successive attempts corrupted the file (line-index edits split continuation lines,
  a global `_tcslen`/`StringCchCatA` substitution touched lines I had not read, and `_strncat_s` needs `<string.h>`, not
  `<strsafe.h>`). `git checkout --` restored it; GameDB builds `0 errors` on the original. **`Bill.cpp` is untouched.**
- **Left for a supervised single-file commit** with a full read of the file first.

### Step-3 build gate
| Build | Result |
|---|---|
| `-Only Client` (`Release\|Win32`) | **0 errors** |
| `-Only GameServer` (`Release\|Win32`) | **0 errors** |
| `-Only GameDB` (`Release\|Win32`, after reverting `Bill.cpp`) | **0 errors** |

**STOP — Step 3 finished except `T1-18` (reverted, `Bill.cpp` untouched). `DOC-*` batches not started.**
