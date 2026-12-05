# GoonZuWorld dead-code audit — final report

Scope: all of `src/GoonZuWorld` (2,764 files / 1.97M lines at the start of this
pass). Work was committed in six batches on `agent/deepseek-workspace`, each
verified by a full clean rebuild of all four targets (GameDBCore, Server, Client,
Launcher), 17/17 `server_manager` tests, and a refreshed patch payload that was
downloaded and hash-compared against the build.

Every deletion was gated on proof that no live code names the removed symbol. The
one rule that was never relaxed: if the compiler still needs it, it stays.

## What was removed, by kind

| Kind | Count | Commit |
|---|---|---|
| Fully commented-out files | 26 (~7,600 lines) | `82fb1df` |
| Uncompiled `.cpp` nothing references | 20 (~9,000 lines) | `d63b432` |
| Commented-out `/* */` code | 1,189 lines in 71 files | `527ae18` |
| Zero-byte stubs + a shadowed header | 4 files, 1 folder | `2f08ede` |
| Legacy `*Old` item structs | 5 structs, 47 lines | `7f125cd` |
| Line-commented (`// code`) | 3,043 lines in 192 files | `de4aff1` |

Plus, earlier in the same branch: 47 legacy Client dialogs and duplicates
(`51bcc0b`, `ca2e910`), 19 fully-commented files and 29k commented lines
(`d167c3d`), 41 unused classes (`fd7acc3`), 18 orphan headers (`7e2fc0a`), and the
dead `Apex`/`BugTrap` trees (`33457e3`).

Net on the branch: **683 files changed, 85,870 deletions.**

## Per area

| Area | Before | After | Notes |
|---|---|---|---|
| `Client` | 738 files / 406k | 707 / 390k | 17 uncompiled `.cpp`, 25 commented files |
| `common` | 207 / 206k | 204 / 204k | 3 uncompiled, 1 zero-byte |
| `Server` | 236 / 235k | 235 / 234k | `ChristmasEventManager` folder removed entirely |
| `CommonLogic` | 146 / 92k | 146 / 92k | 2 zero-byte gone |
| `Lib` | 44 / 36k | 43 / 36k | `NLua` confirmed live (Lua used by `CharManager_Lua.cpp`) |
| `GMSystem` | 3 / 3k | 3 / 3k | nothing dead found |
| `mapEdit` | 7 / 2.3k | 7 / 2.3k | all 7 compiled and live |
| root files | 1,383 / 985k | 1,346 / 965k | `GoonZuPCH.cpp` kept (it is the `/Yc` source) |

## Near-identical folders: what was checked

The brief asked specifically for folders that look like duplicates.

**Removed:** `Server/ChristmasEventManager/` — its `GachaManager.cpp` was fully
commented and its `GachaManager.h` was fully commented. The header looked
heavily used (30 files `#include "GachaManager.h"`), but every one of those 30
spells the path explicitly (`../../Server/GachaManager/GachaManager.h`), so none
resolved into `ChristmasEventManager/`. Basename matching said "used"; resolving
each include against its own directory proved it was shadowed and unreachable.

**Confirmed live, kept:** three cases that look like duplicates but are parallel
features, each constructed in `CommonLogic.cpp` and driving different systems:

- `common/DailyQuest`, `DailyQuest2`, `DailyQuest3` — `CDailyQuestMgr`,
  `CDailyQuest2Mgr` and `CDailyQuest3Mgr` are all instantiated.
- `Server/GachaManager` vs `Gacha2Manager` — `CGachaManager` and
  `CGacha2Manager` are both instantiated.
- `Client/Interface` (legacy) vs `Client/ninterface` (new) — both compiled, 50 and
  355 `.cpp` respectively. The old set is still referenced from `Client.cpp`,
  `MouseOperation.cpp` and `mainfunction.cpp`.

The `GZMacroAnalysis` vs `AutoMacroMgr` pair from the original question are
unrelated: `cltGMA` records the mouse-move stream to `goonzu.gma`, while
`CAutoMacroManager` scans the process list for `"OK군주SPlus.exe"` to detect an
auto-play tool. Both live.

## What was deliberately left, and why

These are the honest limits of automated verdicts in this codebase.

**11 legacy `Client/Interface` headers** whose `.cpp` is gone but which live code
still `#include`s directly (`PartyDlg.h`, `PersonalShopDlg.h`, `PrivateChatDlgMgr.h`
and eight more). Each supplies declarations that are still used, so only their
`.cpp` was dead.

**2 uncompiled `.cpp`** — `RichEditChatDataMgr.cpp` and
`MyGuildMasterHuntMap.cpp`. Both implement classes that live files name, so their
call sites need reading rather than a name match.

**~6,859 comment-only lines (0.7% of the tree).** The removeable commented code
is essentially exhausted. What remains needs per-line judgement: the `//`-runs that
mix prose with fragments, and the `/* */` blocks that straddle live code.

**The "unused class" scan was not acted on.** It reported 40 classes, but
spot-checking showed its counter unreliable: `cltGateInfo`,
`sRequest_PingTest`, `SDrop`, `strGMAHeader_V1`, `cltquestclearcondinfo` and
`compare_Guild_Member_Sort` are all genuinely used (local variables, `sizeof`,
sort comparators). Only the five `*Old` structs survived manual checking, because
each has literally one occurrence in the tree.

## Process notes worth keeping

Removing a `/* */` block is genuinely risky and broke the build six times
before the rules were right: `//****` banners read as `/*` openers; `else*/`
and `}/*` closing on a line that still has live code; `#ifdef` inside a block
whose `#endif` straddles the boundary; blank raw lines ending a region early;
a `*/` that closes on the following line; and a region whose first real
content must be the opener. The rules that finally worked are in the commit
message for `527ae18`.

Removing a line that is entirely `//` is structurally safe by construction — it
cannot dangle a brace, an `else` or a directive — which is why the last and
largest batch (`de4aff1`, 3,043 lines) went through first time.

Two changes had to be reverted: a sweep that stripped `<windows.h>` from
vendored DirectX headers, and a forward-declaration sweep that removed
`class cltBankVary;` (never defined, but used as a pointer parameter type, so the
declaration is required). Forward declarations are no longer removed
automatically.

The `ChristmasEventManager` keept-or-delete decision also covers a class of
mistake worth naming: a filename can exist twice in the tree, and only the
spelled `#include` path tells you which copy a file actually receives.



---

# Second run — additions

## The two loose ends from the first run, both resolved

**The 2.4 MB client size change was a build-mode artifact, not code.** Measured
directly: the same source builds to **8,792,576 bytes with `-Rebuild`** and
**11,205,120 bytes with `-Fast`** — a difference of **2,412,544**, which is the
2.4 MB that looked like growth. An incremental link keeps sections a full rebuild
would discard. So `-Fast` must never be the build a patch payload is deployed
from; this run re-verified every deployment with a full `-Rebuild`.

**The `.orig.bak` files shipped to players were a real bug, now fixed.** Six
editor backups (210,578 bytes) were in the manifest of 185 files. Two causes:

- `patch_server.rebuild_manifest()` hashed **everything** in `patch_files/`,
  including backups. It now skips `*.orig.bak`, `*.bak` and `*.tmp`.
- `content_manager`'s write path took a `<file>.orig.bak` copy next to *every*
  target it wrote, including the `patch_files/` staging copy, where a backup is
  pointless. Backups are now taken only for the live server and client files.

Manifest went from 185 files / 71,878,597 bytes to 179 / 71,668,019, and 18 stale
backups were removed from `patch_files/` and `Luminary_Client/`.

## Nine more legacy Client/Interface folders deleted (~1,060 lines)

`ForeignMerchant`, `FriendDlg`, `MonsterInfoDlg`, `Notify_GetItem_From_Monster`,
`PartyDlg`, `PartyInviteDlg`, `PersonalShop`, `PrivateChatDlg`,
`ResidentsChatDlg`.

These were the "11 legacy headers" the first run left because they looked used.
They were not. Three of them looked referenced only because a sibling
`XBaseInfo.h` in the same folder contained:

    class CPartyDlg;
    extern CPartyDlg g_PartyDlg;

A forward declaration plus an `extern` global that is declared in exactly one
place in the tree, never defined, and whose BaseInfo header is itself not
compiled. The other eight dialog classes are named by no live file at all.

The remaining **31** `Client/Interface` folders were checked the same way and
**every one is live** — each header is genuinely `#include`d by `Client.cpp`,
`Client-System.cpp`, `MouseOperation.cpp` and friends. So `Client/Interface` is
done: 9 dead folders removed, 31 live ones kept.

## Final tree state

| Area | uncompiled .cpp | zero-byte |
|---|---|---|
| Client | 2 | 0 |
| common | 0 | 0 |
| CommonLogic | 0 | 0 |
| Lib | 0 | 0 |
| GMSystem | 0 | 0 |
| mapEdit | 0 | 0 |
| Server | 0 | 0 |

The 2 remaining uncompiled files (`RichEditChatDataMgr.cpp`,
`MyGuildMasterHuntMap.cpp`) were checked and both implement classes that live
files name, so they stay.

`src/GoonZuWorld` is now 2,505 files / 28 MB. Branch total: **714 files changed,
86,907 deletions.**

