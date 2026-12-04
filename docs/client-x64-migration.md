# Goonzu_Client — Native x64 Port Investigation

**Scope:** `src\GoonZuWorld\Client` (the `GoonZuWorld_Client` project) and everything it compiles against: `src\GoonZuWorld\Lib`, `src\GoonZuWorld\common`, `src\GoonZuWorld\CommonLogic`, `src\Libs` (`NLib`, `ITZNetLib`, `NStatistics`, `Unzip`), plus `src\GoonZuWorld\GoonZuWorld_Client.vcxproj`.

**Reference migration:** server commit `51ee24f` ("feat(x64): migrate unified Goonzu_Server and GameDBCore to native x64"), whose commit message enumerates the nine defect classes it had to repair. Those are used here as the checklist.

**Method.** Every claim below was produced by decoding sources with the CP949 → CP1252 → UTF-8 fallback chain, stripping comments, and matching over the whole non-empty tree (2,843 `.cpp`/`.h` files under `src`, of which **1,399** are in `Client` and **1,392** `.cpp/.h` in `Client` alone). Counts are *live* (non-comment) hits unless stated otherwise. `.lib` machine types were read from the COFF archive headers. Nothing was rebuilt and no file was modified: every "would break" statement is inferred from code, not observed in a running binary.

Legend: **VERIFIED** = read in the sources at the cited file:line. **LIKELY** = mechanism confirmed but the runtime consequence is inferred. **UNKNOWN** = needs a build/tooling step to answer.

---

## Overview

The client is a DirectDraw 7 / Win32 GUI program that also compiles a large slice of server-side logic (`_SERVER`-guarded code from `common`, `CommonLogic`, `Server\Protocols`) into the same binary. The good news for an x64 port is that the **wire protocol itself is not the problem**: `cltMsg` is a fixed 4 KB POD buffer under `#pragma pack(1)` (`CommonLogic\MsgType.h:2948-2997`), and every message body it carries is a `class` whose serialization is done with `sizeof` of a value type, never a pointer — the same conclusion the server migration reached for its 470 structs. The generated strong name for this category is therefore *struct layout inside the binary*, not struct layout on the wire.

The real blockers sit in five places, in this order of danger:

1. **Persisted binary layouts that contain `time_t`** — only one site, but it is silent corruption of a file written by every player (`GMA.h` / `GMA.cpp`), plus a second `time_t`-sized value (`_timeb.millitm`) typed `%03hu` in `CaptureJPG.cpp`.
2. **Prebuilt x86 libraries with no x64 counterparts**, including a 100% x86 third-party static library that is compiled *by source* into the client (`NkCommon`), and a DLL-loading runtime for it that is not in this tree at all.
3. **The `DirectX SDK (June 2010)\Lib\x86` include/library pair**, which has an `x64` twin that already exists on the machine and is already used by the server project.
4. **Two live `SetWindowLong`/`(LONG)proc` subclasses** (and three more that are commented out) that are correct on Win32 and would truncate a 64-bit `WNDPROC` on x64.
5. **`_GRAPHICS_ASMCODE` is an *inverted* build switch**: it is enabled by a bare `#ifdef _M_IX86` in a header, so on x64 it silently switches the client to the C++ reference paths in `NGraphics` — those paths must be *verified*, not assumed, because on Win32 the client has never executed them.

There is **no IOCP usage in the client** (`ITZNetIOCP.cpp` is already x64-correct and is not part of the client's `AdditionalDependencies`; `Client.h` does not reference it). There is **no ODBC usage in the client**. There are **zero** `ZeroMemory(this, …)` calls on a class with a vtable. Those three server-migration categories are clean for the client, and section 7/9 say so with counts.

---

## Blockers ranked by severity

| # | Blocker | Evidence | Failure mode | Category |
|---|---|---|---|---|
| 1 | `strGMAHeader_V2` has `time_t` mid-struct and is written/read with raw `sizeof` | `Client\GZMacroAnalysis\GMA.h:38-56`, `GMA.cpp:57,240,270` | Every field after `t_recoredtime` shifts by 4 bytes; `.gma` files written by x64 clients are unreadable by Win32 clients and vice-versa; the reader then reads garbage `lTotalDataNum` and `fread`s a bogus count into a **fixed-size 6000-entry buffer** | 5 |
| 2 | `NkCommon` is a 100% x86 prebuilt library, compiled from source for x64 into the client's build, and the client calls its *runtime* (`NkCore`/allocator) without any visible initialisation | `Libs\NLib\NTech\Src_NkCore\NkCommon\NkStdAllocator.cpp:73,95` (`NkAssert(sizeof(size_t) == 4)`), `NkCommon.vcxproj:162-179` (x64 config exists), client has **no** `NkCore::` reference | Header-only templates (`NkVector`, `NSafeTArray`) run without the allocator being initialised; a 64-bit alignment/allocator contract written for 32-bit | 3 |
| 3 | `ijl15.lib` (Intel JPEG) — 9/9 members `0x014c`, no x64 anywhere in the repo; accidental `_WIN64` guard already disables screenshots | `Client.vcxproj:83,115`; archive scan; `Lib\ScreenShot\CaptureJPG.cpp:15,202-203` | `LNK1112` module machine type conflict under x64 | 3 |
| 4 | OpenAL/ALut/ogg/vorbis (`ALut.lib`, `OpenAL32.lib`, `ogg_static.lib`, `vorbis_static.lib`, `vorbisfile_static.lib`) — all `0x014c`; the code path is **not** guarded the way the server's was | `Client.vcxproj:83,115`; `Lib\Sound\SoundMgr.cpp:5`, `OggObj.cpp:5` (guarded) but `SoundMgr.h:19` `#if !defined(_SERVER) && !defined(_WIN64)` guards a *header* | `LNK1112`; and if merely `_WIN64`-guarded, sound is silently dead in the x64 client | 3 |
| 5 | DirectX SDK June 2010 `Lib\x86` hard-coded; `ddraw.lib`, `dsound.lib`, `dxguid.lib`, `DxErr.lib`, `quartz.lib`, `strmiids.lib`, `D3DX`/`d3dx9` usage all come from that one include path | `Client.vcxproj:61,82,93,114`; `Lib\NGraphics\Graphics.h:6-7`, `GoonZuPCH.h:41-42` | LNK1112 against the x86 import libs; the server project at `GoonZuWorld_Server.vcxproj:184,214` already uses `Lib\x64` | 3 |
| 6 | Two live `SetWindowLong(…, GWL_WNDPROC, (LONG)StaticEditSubProc)` sites; three more commented out | `Interface\PartyDlg\PartyDlg.cpp:162,316`; `Interface\ResidentsChatDlg\ResidentsChatDlg.cpp:141,214` (live); `Interface\ChatDlg\ChatDlg.cpp:139,214` and `Interface\LoginClient\LoginClient.cpp:834-838,1178-1182` (commented) | Truncated 64-bit `WNDPROC` → stack-heap mismatch / AV on `WM_CHAR` in party + residents chat | 4 |
| 7 | `LONG_PTR`/`WNDPROC` stored in `WNDPROC m_OldEditProc` then restored by the same non-`Ptr` call | same sites | as #6 | 4 |
| 8 | `_graphics_asmcode` flips to *off* on x64 — the C++ fallbacks in 17 `NGraphics` files have never executed on Win32 | `Lib\NGraphics\Graphics.h:9-11`; **no** project/props define it (verified by scanning every `.vcxproj/.props/.targets`) | On x64 the client runs 96 untested C++ blitter paths; correctness (and speed) unknown | 1 |
| 9 | `Lib\WebHTML\WebHTML.c` is a **`.c` file compiled with `/TP` absent** and contains `GetWindowLongPtr`/`SetWindowLongPtr`/`LONG_PTR` at 12 sites | `Client.vcxproj` `ClCompile Include="Lib\WebHTML\WebHTML.c"`; `WebHTML.c:110,1578,1586,1621,1760,1881,1964,2094,2192,2239` | Compile error under `/TC` (C mode) since `LONG_PTR`/`GetWindowLongPtr` are not declared for C in SDKs that gate them behind `_WIN64`; needs a `/TP` switch or an explicit project item metadata change | 1 |
| 10 | `CDormancyInfo`, `CDormancyEquipItemMgr`, `CDormancyPointItemMgr` are `ZeroMemory(this, sizeof(this))`-ed in constructors and **are** the vtable carrier? — **no**: they are POD (verified) — *but* their sibling `*Reward` classes are virtual | `CommonLogic\DormancyAccountSystem\DormancyInfo.cpp:6`, `DormancyEquipItem.cpp:72`, `DormancyPointItem.cpp:33` vs virtual in `DormancyEquipItemReward.h:21`, `DormancyPointReward.h:20` | No vtable hazard at these three sites; listed here only so it is not misclassified. See §7 for the affirmative result | 7 (clean) |

Anything in the table with a "clean" note is kept deliberately: the category was named as high-risk, so the negative result is the deliverable.

---

## 1. Inline assembly

### 1.1 What exists

| File | Line | Language | Compiled into client? | What it does |
|---|---|---|---|---|
| `src\Libs\NLib\NProfile.cpp` | 19-35 | x86 `__asm` + `_emit 0Fh / 31h` (RDTSC opcode) | **Yes** — `Client.vcxproj:1336` `<ClCompile Include="..\Libs\NLib\NProfile.cpp" />` | `Profile_Get_Ticks(_int64*)`: pushes edx/ecx, reads TSC via the hand-emitted FDIV-less `rdtsc` bytes, writes edx:eax into `*ticks` |
| `src\GoonZuWorld\Lib\NGraphics\Graphics_PutZpr16.cpp` | 70, 341, 430, 525, 614 | x86 `__asm` blocks | **Yes** — `Client.vcxproj:1072` | 5 hand-written blitters (`PutZpr16T` family): EDI=dest, ESI=colour table, EBX=x cursor, EDX=source stream; RLE decode of `COLOR_TRANS` runs directly into the 16-bpp surface |
| `src\GoonZuWorld\Lib\NGraphics\Graphics_PutMpr16.cpp` | 61, 320, 431, 546, 655 | x86 `__asm` | Yes (`:1060`) | 5 blitter variants (Mpr = masked/pattern sprite) |
| `Graphics_PutMpr16A.cpp` | 71, 354, 479, 608, 733 | x86 `__asm` | Yes (`:1061`) | 5 |
| `Graphics_PutMpr16E.cpp` | 140, 309, 867, 1044, 1225, 1402, 1587, 1764, 1945, 2122 | x86 `__asm` | Yes (`:1062`) | 10 |
| `Graphics_PutSpr16A.cpp` | 65, 224, 476, 580, 690, 794, 1051, 1156, 1267, 1372 | x86 `__asm` | Yes (`:1063`) | 10 |
| `Graphics_PutSpr16E.cpp` | 131, 280, 555, 703, 1216, 1371, 1532, 1687, 1851, 2006, 2167, 2322, 2841, 2997, 3159, 3315, 3479, 3635, 3797, 3953 | x86 `__asm` | Yes (`:1064`) | 20 |
| `Graphics_PutSpr16EF.cpp` | 62, 207, 442, 536, 637, 732, 973, 1069, 1171, 1267 | x86 `__asm` | Yes (`:1065`) | 10 |
| `Graphics_PutSpr16N.cpp` | 54, 188, 403, 492, 587, 676, 897, 987, 1083, 1173 | x86 `__asm` | Yes (`:1066`) | 10 |
| `Graphics_PutSpr16SA.cpp` | 23, 205, 318, 500 | x86 `__asm` | Yes (`:1067`) | 4 |
| `Graphics_PutSpr16ST.cpp` | 23, 198, 295, 470 | x86 `__asm` | Yes (`:1068`) | 4 |
| `Graphics_PutSpr16T.cpp` | 56, 192, 410, 499, 594, 683, 907, 997, 1093, 1183 | x86 `__asm` | Yes (`:1069`) | 10 |
| `Graphics_PutAlpha16.cpp` | 60 | x86 `__asm` | Yes (`:1059`) | 1 |
| `Graphics_PutXpr16.cpp` | 55 | x86 `__asm` | Yes (`:1070`) | 1 (note: the *guard* at `:21` is `#ifndef`, and the `#ifndef` at `:178` is commented out — see §1.3) |
| `src\Libs\NLib\NDraw_PutSpr16T.cpp` | 51, 180, 396, 485, 580, 669, 893, 983, 1079, 1169 | x86 `__asm` | **Yes** — `Client.vcxproj:1330` | 10 — a duplicate of the `NGraphics::PutSpr16T` family on the older `NDraw` DIB path |
| `src\GoonZuWorld\Lib\NLua\include\luaconf.h` | 562 | `#define lua_number2int(i,d) __asm fld d __asm fistp i` | **No** — under `#if defined(_MSC_VER)` + `LUA_NUMBER_DOUBLE` + **not** `LUA_WIN64`/x64 branch (the header's own `#if` at 557 selects `_ftol2`/`__dtoul` on non-x86) | Lua double→int conversion macro |
| `src\Libs\NLib\lua\src\luaconf.h` | 563 | same macro | **No** — same guard chain | as above |

**Totals:** 99 `__asm`-family line hits across 2,836 non-empty sources under `src`; **96** are in `GoonZuWorld\Lib` + `Libs\NLib`; **0** in `src\GoonZuWorld\Client`, **0** in `src\GoonZuWorld\common`, **0** in `src\GoonZuWorld\CommonLogic`, **0** in `src\GoonZuWorld\Lib\Sound`, **0** in `src\Libs\ITZNetLib`, **0** in `src\Libs\NStatistics`. (Client subtree: **0 hits / 1,392 files**.)

### 1.2 Is `_GRAPHICS_ASMCODE` enabled for the client build? — VERIFIED

`src\GoonZuWorld\Client\GoonZuWorld_Client.vcxproj` **does not define it**. The only preprocessor definitions in the project are:
- `Client.vcxproj:60` Debug: `WIN32;_DEBUG;_WINDOWS;GOONZU;_ENGLISH;USE_MINIDUMP;_SAFE_MEMORY;_CRT_SECURE_NO_WARNINGS;_WINSOCK_DEPRECATED_NO_WARNINGS;_CRT_NONSTDC_NO_DEPRECATE`
- `Client.vcxproj:92` Release: `WIN32;NDEBUG;ENGLISHNDEBUG;_WINDOWS;GOONZU;_ENGLISH;USE_MINIDUMP;_SAFE_MEMORY;…`

It is set **inside a header**, not by the build:

```cpp
// src\GoonZuWorld\Lib\NGraphics\Graphics.h:9-11
#ifdef _M_IX86
#define _GRAPHICS_ASMCODE
#endif
```
*(VERIFIED, read in CP949.)* A scan of **every** `.vcxproj`, `.props` and `.targets` file in the repository for `_GRAPHICS_ASMCODE` returns **0 hits**, and there is no `Directory.Build.props` / `Microsoft.Cpp.$(Platform).user.props` in `src\GoonZuWorld` (directory listing is clean).

**Consequence — the opposite of what the task description assumed.** Because `_GRAPHICS_ASMCODE` is defined *only* when `_M_IX86` is defined, the `#ifndef _GRAPHICS_ASMCODE` fast C++/assembly split in each file resolves as:

| Build | `_M_IX86` | `_GRAPHICS_ASMCODE` | Which branch compiles |
|---|---|---|---|
| Win32 (today) | defined | defined | `#ifndef … #else <asm> #endif` → **the x86 `__asm` blocks are the ones that are live** |
| x64 (target) | **undefined** | **undefined** | `#ifndef` is true → **the C++ loops are live**, `__asm` is never parsed |

So the good news is that **the x64 build does not need to port a single line of inline assembly in `NGraphics` / `NDraw_PutSpr16T`** — the `#ifdef _M_IX86` guard already turns them off, exactly as the server migration did (there too the guard is `_M_IX86`). The bad news is that the *other* branch — the plain-C++ RLE loops guarded by `#ifndef _GRAPHICS_ASMCODE` at e.g. `Graphics_PutZpr16.cpp:24-64`, `Graphics_PutSpr16T.cpp:24`, `Graphics_PutMpr16.cpp:23` — is **compile-only dead code on Win32 today, and becomes the only implementation on x64 (LIKELY)**. It is a full second implementation of every blitter, written by hand with its own RLE semantics. Whether it matches the assembly bit-for-bit (sprite edges, `COLOR_TRANS` run lengths, the 255 special case at `Graphics_PutZpr16.cpp:38-49`) is **UNKNOWN** and must be validated by comparison screenshots before shipping.

One file breaks the pattern and is worth flagging: `Graphics_PutSpr16ST.cpp`, `Graphics_PutSpr16SA.cpp` use `#ifdef _GRAPHICS_ASMCODE` at `:22`/`:23` (not `#ifndef`), and `:294`/`:317` again `#ifdef`. This is the "`#ifdef` inversion" the server commit message mentions ("fix PutZpr16 `#ifdef` inversion"); the **comments** at `Graphics_PutXpr16.cpp:21,178` and `Graphics_PutXpr16A.cpp:26,230` show the same surgery was partly applied. Those files therefore compile **both** paths or the **wrong** path depending on the macro, which is why they must be re-read one by one rather than trusted to the pattern.

### 1.3 x64 replacements

| Site | x64 replacement |
|---|---|
| `NProfile.cpp:19-35` | Already present: the `#else` branch at `NProfile.cpp:32-34` calls `*ticks = (signed __int64)__rdtsc();` with `#include <intrin.h>` at `:11` — **the server migration already landed this fix and it is unconditionally safe for both targets**. Nothing to do. |
| Any remaining `__asm` inside a `#ifdef _M_IX86` block in `NGraphics`/`NDraw_PutSpr16T` | Nothing — the guard is correct. Optional: delete the `#ifdef _M_IX86` *and* the assembly outright to reduce the shipped binary, since it can never be selected on x64. |
| The C++ fallbacks (`#ifndef _GRAPHICS_ASMCODE` branch, 17 files) | These become the shipping code path. Treat them as new code: unit/visual tests against a Win32 reference build is the only safe acceptance test. Do **not** delete them. |
| `NLua\include\luaconf.h:562` / `lua\src\luaconf.h:563` | Upstream Lua 5.1 already guards this macro (`:557-558` `#if defined(__i386) || defined (_M_IX86) || defined(__i386__)`); on x64 the header selects the `__ftol2`/`union` path. **No change needed** — but verify that `lua_number2int` on x64 does not silently truncate a 64-bit `double` into a 32-bit `int` where a pointer-sized `lu_Integer` is expected (it is an `int` in both; OK). |

---

## 2. Architecture conditionals

### 2.1 Every conditional in the tree (VERIFIED)

Full enumeration of preprocessor conditionals mentioning `_WIN`, `_M_`, `_SERVER`, `x86` (2,836 file scan):

| file:line | Conditional | Client build today (Win32) | On x64 |
|---|---|---|---|
| `Lib\NGraphics\Graphics.h:9-11` | `#ifdef _M_IX86` → `#define _GRAPHICS_ASMCODE` | active | **dead → asm disabled (desired)** |
| `Lib\NLua\include\luaconf.h:557` | `(defined(__i386) \|\| defined(_M_IX86) \|\| defined(__i386__))` | takes x86 branch | takes generic branch |
| `Libs\NLib\lua\src\luaconf.h:558` | same | same | same |
| `Libs\NLib\NProfile.cpp:19` | `#ifdef _M_IX86` (`__asm rdtsc`) / `#else __rdtsc()` | asm | `__rdtsc()` — **implemented** |
| `Libs\Common\CrashHandler.cpp:81 / 122 / 215 / 219` | `_M_IX86` / `_M_X64` / `_M_IX86` / `_M_X64` | x86 stack-walk (`Eip/Ebp/Esp`, `IMAGE_FILE_MACHINE_I386`) and x86 register dump | `#else` at `:89-97` sets `IMAGE_FILE_MACHINE_AMD64` + `Rip/Rbp/Rsp`; `:122-128` prints `0x%016llX`; `:219-228` dumps `RIP/RSP/RBP/RAX…R15` — **fully implemented** |
| `common\CommonHeader.h:59` | `#if !defined(_WIN64)` around `#pragma comment(lib, NKCOMMON_*_LIB)` | library auto-linked | **library NOT auto-linked** → `NkCommon` dropped from the link (`:59-65`) |
| `Lib\ScreenShot\CaptureJPG.cpp:15` | `#if !defined(_SERVER) && !defined(_WIN64)` → `#include "ijl.h"` | ijl included | **ijl off** |
| `Lib\ScreenShot\CaptureJPG.cpp:202` | `#if defined(_SERVER) \|\| defined(_WIN64)` → `return FALSE;` | ijl path used | **`SaveAsJPEG()` becomes a stub returning FALSE** (LIKELY loses screenshot-to-JPEG silently) |
| `Lib\Sound\SoundMgr.h:19` | `#if !defined(_SERVER) && !defined(_WIN64)` | OpenAL headers | off |
| `Lib\Sound\SoundMgr.cpp:5`, `SoundObj.cpp:4`, `OggObj.cpp:5` | `#if defined(_SERVER) \|\| defined(_WIN64)` | off | on → sound disabled |
| `Lib\Sound\al.h:29`, `alc.h:11`, `os_types.h:27` | `#ifdef _WIN32` (AL_API calling convention only) | fine | fine (still `_WIN32` on x64) |
| `common\main.cpp:413,796`, `GMSystem\GMProtocol.cpp:7,202`, `CommonLogic\Marriage\MarriageManager.cpp:248`, `common\Event\MofuMofu\MofuMofu.cpp:532`, all `Server\Server-*.cpp` `_SERVER` guards | `#ifdef _SERVER` | off | off (**unchanged**; `_SERVER` is not implied by `_WIN64`) |
| `Server\GameDBCore\GameDB.h:111` | `#if defined(USE_MINIDUMP) && !defined(_GAMEDBCORE_LIB) && !defined(_SERVER)` | on (client compiles `Server\GameDBCore` headers via `AdditionalIncludeDirectories`) | on — unchanged |
| `Launcher\ncrypt.h:8,18` | `#pragma pack(push,1)` | N/A | N/A (Launcher is a separate, Win32-only project — `LuminaryLauncher.vcxproj` has no x64 platform) |

**Not present anywhere**: no `#ifdef _WIN64 && !_WIN32`, no `#if defined(_M_X64) || defined(_M_AMD64)` branch that is missing an implementation, no `WINVER`/`_WIN32_WINNT` overrides. `GoonZuPCH.h` (49 lines) defines none of them.

### 2.2 Branches that become dead vs newly-active

**Become dead on x64 (desirable, no work):**
- the x86 `__asm` in `NProfile.cpp` — but its `#else` is implemented;
- the x86 `__asm` in `NGraphics`/`NDraw` — the `#ifndef` C++ path *replaces* it;
- the x86 stack-walk in `CrashHandler.cpp` — `#else` is implemented;
- `lua_number2int`'s x86 branch — the generic branch is implemented.

**Become newly-active on x64 (work needed):**
- `SoundMgr.cpp:5`, `SoundObj.cpp:4`, `OggObj.cpp:5`: their `_SERVER || _WIN64` branch turns sound **off**, so the client builds with the OpenAL headers never included and the sound class becomes a stub. **This is the exact same shape as the server's fix, so the "replacement" already exists in the tree — but for the *client* the correct policy is the opposite of the server's:** the client *must* keep sound, so `_WIN64` must be removed from those guards and real x64 OpenAL libs supplied instead (see §3.5).
- `CommonHeader.h:59`: `NkCommon` stops being auto-linked. Since the client includes `<ddraw.h>`, `<d3d.h>`, `NTech\sdk\nkcore\Include\NkCore.h`, `NkVector.h`, `NkRbTreeMap.h` via `CommonHeader.h:45-47`, and uses `NSafeTArray<…>` (e.g. `CommonHeader.h:82-83`, `ItemUnit.h:1306-1310`, `SystemNPC.h:119-122`) these are **header-only templates** (VERIFIED: the `Nk*` headers contain the class definitions, `.inl` files carry the bodies) — but `NkStdAllocator.cpp:73`/`95` still contains `NkAssert(sizeof(size_t) == 4)` and is **built into the client via the project reference** `Client.vcxproj:2673-2675` → `NkCommon.vcxproj`, which has an x64 configuration (`NkCommon.vcxproj:14,18,41-44,127-152`).

  **Two consequences, both easy to miss:** (a) on x64 the `NkAssert` fires in debug, and in release the hard-coded 4-byte copy at `NkStdAllocator.cpp:74-77,96-99` writes/reads only **4 of 8** bytes of `size_t`, silently corrupting the size header it stores in front of aligned blocks; (b) the client **never calls `NkCore::Initialise`/`new NkCore`** — a full scan of `Client` for `NkCore::`, `NkCore.h`-qualified symbols or `NkCore` construction returns 0 hits — so even the *Win32* client runs the `Nk*` containers without any `NkCore` being created (`NkCore.cpp:55-57` is what assigns `ms_pkAllocator`). This is LIKELY a live latent bug independent of architecture, and it must be resolved before x64 makes it five times more likely to bite (the failing assert is `sizeof(size_t) == 4`).

- `CaptureJPG.cpp:202`: on x64 `SaveAsJPEG` returns `FALSE` immediately. That path is reachable from the screenshot feature (the file's other member, `MakeFullPathName`, is where the `time_t`/`_timeb` formatting lives — see §5.6). Decide: drop JPEG screenshot in x64, or replace `ijl15` with WIC (`IWICBitmapEncoder`/`GUID_ContainerFormatJpeg`) which is built into Windows and x64-native.

**Missing x64 implementations:** none found in the client/shared code. Every `#else`/`#elif` chain in `CrashHandler.cpp` and `NProfile.cpp` has a real x64 body already (landed by `51ee24f`).

---

## 3. Prebuilt libraries

### 3.1 What the client links (VERIFIED)

`GoonZuWorld_Client.vcxproj`, both configurations (`:82-83` Debug, `:114-115` Release):

```
AdditionalLibraryDirectories: ./LIB/SCREENSHOT; ./Lib/Sound; ./Lib/NLua/lib; ../Libs/Unzip;
                              C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Lib\x86
AdditionalDependencies:       ijl15.lib; Advapi32.lib; Oleaut32.lib; ddraw.lib; dsound.lib; dxguid.lib;
                              ws2_32.lib; DxErr.lib; comCtl32.lib; winmm.lib; Comdlg32.lib; Wininet.lib;
                              netapi32.lib; Dbghelp.lib; legacy_stdio_definitions.lib; quartz.lib;
                              strmiids.lib; imm32.lib; iphlpapi.lib; ALut.lib; ogg_static.lib;
                              OpenAL32.lib; vorbis_static.lib; vorbisfile_static.lib; zlibstat.lib;
                              bcrypt.lib
```

Project references (`Client.vcxproj:2673-2681`): `NkCommon`, `NStatistics`, `lua513`.

### 3.2 Machine types of every `.lib` in the repo (VERIFIED — read from COFF archive member headers)

| Library | Members by machine | Verdict |
|---|---|---|
| `src\GoonZuWorld\Lib\ScreenShot\ijl15.lib` | 11 members, **9 × `0x014c` (i386)** | **x86-only** |
| `src\GoonZuWorld\Lib\Sound\ALut.lib` | 4 members, **1 × `0x014c`** | **x86-only** |
| `src\GoonZuWorld\Lib\Sound\OpenAL32.lib` | 100 members, **3 × `0x014c`** (import lib for `OpenAL32.dll`) | **x86-only** |
| `src\GoonZuWorld\Lib\Sound\ogg_static.lib` | 5 members, **2 × `0x014c`** | **x86-only** |
| `src\GoonZuWorld\Lib\Sound\ogg.lib` | 49 members, **3 × `0x014c`** (not in `AdditionalDependencies`; dead) | x86-only, unused |
| `src\GoonZuWorld\Lib\Sound\vorbis_static.lib` | 22 members, **19 × `0x014c`** | **x86-only** |
| `src\GoonZuWorld\Lib\Sound\vorbisfile_static.lib` | 4 members, **1 × `0x014c`** | **x86-only** |
| `src\GoonZuWorld\Lib\NLua\lib\lua5.1.lib` | 32 members, **29 × `0x014c`** | x86-only, **not linked** (the project links `lua513` built from source instead) |
| `src\GoonZuWorld\Lib\NLua\lib\luaD5.1.lib` | 32 members, **29 × `0x014c`** | x86-only, not linked |
| `src\Libs\NLib\NTech\sdk\nkcore\lib\release\NkCommon.lib` | 21 members, **18 × `0x014c`** | x86-only — **and the client picks this one up through `#pragma comment(lib, …)` at `CommonHeader.h:51-64` while `_WIN64` is undefined** |
| `src\Libs\NLib\NTech\sdk\nkcore\lib\x64\release\NkCommon.lib` | 21 members, **18 × `0x8664` (AMD64)** | **x64 build EXISTS** (directory `lib\x64\release` is empty apart from this file) |
| `src\Libs\Unzip\zlibstat.lib` | 23 members, **20 × `0x014c`** | **x86-only** |
| `src\Libs\NLib\build\lua513\Release\lua513.lib` | 32 members, **29 × `0x014c`** | leftover Win32 build output — the project reference `Libs\NLib\lua\lua513.vcxproj` has x64 and builds into `$(SolutionDir)..\build\lua513\x64\<cfg>\` (`lua513.vcxproj:76-90`), which the client's `AdditionalLibraryDirectories` does **not** list |

### 3.3 Replacement decision per library

| Lib | x64 build in repo? | What is needed |
|---|---|---|
| `ijl15.lib` (Intel JPEG Library) | **No** | Intel never shipped x64 IJL. Either (a) replace `SaveAsJPEG` with WIC JPEG encoder (in-box, x64-native, no lib), or (b) source-build libjpeg-turbo x64 and rewrite `CaptureJPG::SaveAsJPEG` (`CaptureJPG.cpp:205-245` is ~40 lines of `IJL_*` calls). Today's `_WIN64` guard at `CaptureJPG.cpp:15,202` already picks option (c): **disable the feature** — acceptable only if screenshots-as-JPEG are not part of the x64 client deliverable. |
| `ALut.lib` (ALut) | **No** | ALut is a convenience wrapper over OpenAL32; it is tiny. Options: source-build ALut for x64, or re-implement the handful of `alut*` calls used by `Lib\Sound` on top of OpenAL32 directly. |
| `OpenAL32.lib` | **No (import lib only)** | Needs the **x64 import lib for `OpenAL32.dll`** from OpenAL Soft (open source, freely buildable, ships `libs/Win64/OpenAL32.lib`). Also confirm the runtime `OpenAL32.dll` is 64-bit — none is present in `runtime\Client` (which only holds `Goonzu_Client.exe` + `.pdb`), so the DLL comes from the system or from the play dir `..\Luminary_Client`. |
| `ogg_static.lib`, `vorbis_static.lib`, `vorbisfile_static.lib` | **No** | Source-build libogg + libvorbis from `Lib\Sound` (the headers `os_types.h`, `OGG`-family headers are present). These are plain C and build cleanly as x64 — the same replacement the server migration chose ("source build"). |
| `NkCommon.lib` (x86) | **YES — `lib\x64\release\NkCommon.lib` already exists** | Two things: (1) the x64 build must link `lib\x64\release\NkCommon.lib`; the auto-link in `CommonHeader.h:51-64` only chooses between `lib\debug` and `lib\release`, and is wrapped in `#if !defined(_WIN64)` — so on x64 nothing is auto-linked and the project reference to `NkCommon.vcxproj` (which has x64 configs, `:14,18,41-44,127-152`) supplies it via project-to-project linkage. That works, but silently drops the `#pragma comment` path — verify `NkStdAllocator.cpp:73,95`'s `sizeof(size_t) == 4` assert is removed/fixed first. (2) `NkMacroUtil.h:10` `MEMBER_OFFSET` truncates through `int((LONG)(LONG_PTR)…)` — harmless (offsets < 2 GB) but a compile warning. |
| `zlibstat.lib` (x86) | **No — but no replacement needed** | The server migration added a self-contained `src\Libs\Unzip\UnzipX64.cpp` and dropped `zlibstat.lib` from the x64 link (`GoonZuWorld_Server.vcxproj:185,215`'s x64 `AdditionalDependencies` has no `zlibstat.lib`). **The client must do the same.** `src\Libs\Unzip\UnzipX64.cpp` is in the repo with 6 `fread` calls (`:377,407,630,640,645`) and no 32-bit truncation and no inline asm — it is portable as-is. `UnzipX64.cpp` is **not** in the client's `ClCompile` list, so it must be added and `zlibstat.lib` removed from `:83`/`:115`. |
| `ddraw.lib`, `dsound.lib`, `dxguid.lib`, `DxErr.lib`, `quartz.lib`, `strmiids.lib` | **YES — `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Lib\x64`** | These are shipped by the DirectX SDK, both bitnesses. Only the **library directory** must change: `Client.vcxproj:82`/`:114` hard-code `…\Lib\x86`. The server project already uses `…\Lib\x64` at `GoonZuWorld_Server.vcxproj:184,214`. Ditto the two `AdditionalIncludeDirectories` (`Client.vcxproj:61,93`) — `Include` is shared between bitnesses, so no change needed there. |
| `NStatistics.lib` | Built from source via project reference (`NStatistics.vcxproj` has x64) | none; `build.ps1:37-39`'s `Test-StaticLibsExist` already checks `build\NStatistics\x64\…` and `build\lua513\x64\…` and sets NkCommon's x64 path, so the *build script* is half-ready. |
| `lua513.lib` | Built from source via project reference | the client's `AdditionalLibraryDirectories` lists `./Lib/NLua/lib` (the stale x86 folder) but the lib comes from the project reference output, so it is fine. |
| `build\GameDBCore\$(Configuration)\GameDBCore.lib` | server's additional dependency (`GoonZuWorld_Server.vcxproj:121,153`) for **x86**; the x64 configs (`:185,215`) use `..\..\build\GameDBCore\x64\$(Configuration)\GameDBCore.lib` | **The client does not link GameDBCore at all** (it compiles the `Server\GameDBCore` *headers* only, via `AdditionalIncludeDirectories` `./Server/GameDBCore`). So the "build\GameDBCore output path referenced by the client project" does **not** exist in the client project — the reference lives only in the server project. **VERIFIED: no `GameDBCore.lib` entry in `Client.vcxproj`.** |
| Windows SDK libs (`Advapi32`, `Oleaut32`, `ws2_32`, `comCtl32`, `winmm`, `Comdlg32`, `Wininet`, `netapi32`, `Dbghelp`, `legacy_stdio_definitions`, `imm32`, `iphlpapi`, `bcrypt`) | n/a | all bitness-agnostic; resolved from the x64 SDK automatically. `legacy_stdio_definitions.lib` matters because `WebHTML.c` uses the legacy string format (`WebHTML.c:2269-2274` references `_DllMainCRTStartup`). |

### 3.4 DirectX SDK include path

`Client.vcxproj:61,93` include `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)\Include`; `:82,114` link `…\Lib\x86`. `Lib\NGraphics\Graphics.h:6-7` `#include <ddraw.h>` + `<d3d.h>` and `GoonZuPCH.h:41-42` `#include <ddraw.h>` + `<dsound.h>` pull those in. On x64 the **include** path is identical; only `Lib\x86` → `Lib\x64` must change. `d3d.h` (D3D8 era) has no x64 import lib but is header-only (enums/interfaces) and is *not* in `AdditionalDependencies` — VERIFIED: no `d3d8.lib`/`d3dx9.lib` in the dependency list, so the D3D header must be used only for types. If a `D3DX*` symbol turns up at link time, that is a NEW finding to investigate.

### 3.5 Sound is the trap to watch

`Lib\Sound\SoundMgr.cpp:5`, `SoundObj.cpp:4`, `OggObj.cpp:5` compile everything to stubs when `_WIN64` is defined; `SoundMgr.h:19` hides the OpenAL headers on `_WIN64`. The server migration *relied* on exactly this ("Guard x86-only prebuilt libraries on `_SERVER/_WIN64`"). **If the client port copies that guard verbatim, the x64 client silently loses all BGM/SFX with no compile error** — the worst failure mode because it looks like success. The correct client-side change is to *remove* `_WIN64` from those three guards and supply x64 OpenAL/ogg/vorbis libs (§3.3), keeping `_SERVER` only.

---

## 4. Window API and callback signatures

### 4.1 `SetWindowLong` / `GetWindowLong` (non-`Ptr`) — 5 live sites

| file:line | Call | Status |
|---|---|---|
| `Client\Interface\PartyDlg\PartyDlg.cpp:162` | `m_OldEditProc = (WNDPROC)SetWindowLong( m_hChatDataInputEdit, GWL_WNDPROC, (LONG)StaticEditSubProc);` | **LIVE — truncates a 64-bit function pointer** |
| `Client\Interface\PartyDlg\PartyDlg.cpp:316` | `SetWindowLong( m_hChatDataInputEdit, GWL_WNDPROC, (LONG) m_OldEditProc );` | **LIVE — truncates on restore** |
| `Client\Interface\ResidentsChatDlg\ResidentsChatDlg.cpp:141` | `m_OldEditProc = (WNDPROC)SetWindowLong( m_hChatDataInputEdit, GWL_WNDPROC, (LONG)StaticEditSubProc);` | **LIVE** |
| `Client\Interface\ResidentsChatDlg\ResidentsChatDlg.cpp:214` | `SetWindowLong( m_hChatDataInputEdit, GWL_WNDPROC, (LONG) m_OldEditProc );` | **LIVE** |
| `Lib\NGraphics\Graphics.cpp:246` | `SetWindowLong( hWnd, GWL_STYLE, dwStyle );` | **LIVE but safe** — `GWL_STYLE` is a `LONG` by definition; `SetWindowLongPtr` is preferred but `SetWindowLong` on a style is legal on x64 |

Commented-out occurrences (NOT live, but they will be "fixed" by an automated regex — worth knowing):
`Interface\ChatDlg\ChatDlg.cpp:139,214`; `Interface\LoginClient\LoginClient.cpp:834-838, 1178-1182` (11 sites).

**Counts:** 5 live non-`Ptr` calls (4 pointer-valued + 1 style), 17 total line hits including comments, spread over 5 files. The client-side signature of the 4 unsafe ones is:

```cpp
LRESULT CALLBACK CPartyDlg::StaticEditSubProc(HWND, UINT, WPARAM, LPARAM);  // PartyDlg.h:72
WNDPROC m_OldEditProc;                                                     // PartyDlg.h:128
```
Return type already `LRESULT` (correct). The break is purely the `(LONG)` cast and the `GWL_WNDPROC` index.

**x64 replacement (all four):**
```cpp
m_OldEditProc = (WNDPROC)SetWindowLongPtr( m_hChatDataInputEdit, GWLP_WNDPROC, (LONG_PTR)StaticEditSubProc );
…
SetWindowLongPtr( m_hChatDataInputEdit, GWLP_WNDPROC, (LONG_PTR)m_OldEditProc );
```
`Interface\ResidenceCheck\ResidenceCheck.cpp:46` is the **one already-correct** site in the client: `m_OldEditProc = (WNDPROC)SetWindowLongPtr( m_hResidenceEdit, GWLP_WNDPROC, (LONG_PTR)StaticEditSubProc);` — use it as the template. It is also the only file that pairs `SetWindowLongPtr` with `GWL_`-less naming.

Note on the server migration's claim of "14 Set/GetWindowLongPtr sites": in the client tree the *current* `*Ptr` sites are only 3 — `ResidenceCheck.cpp:46`, `CaptureJPG.cpp:270` (`GetWindowLongPtr(hwnd, GWLP_HWNDPARENT)`), `Lib\WebHTML\WebHTMLForNewWindow.cpp:54` (`SetWindowLongPtr(hwnd, GWLP_USERDATA, 0)`). So the client is *mostly un-migrated* here; the server's 14 were in server-side dialog code.

### 4.2 `BOOL`-returning dialog procedures — essentially none in the client

The server did 493 four-argument dialog procs `BOOL` → `INT_PTR`. **In the client that transform is already done**, which is why this category is far smaller than expected:

- `static/global` proc declarations: **259** `INT_PTR CALLBACK` (VERIFIED, across `Client`), **27** `LRESULT CALLBACK` (window procs and subclass procs), **0** `static BOOL CALLBACK`, **0** `BOOL PASCAL`, **0** `BOOL __stdcall`.
- `DLGPROC` used as a *parameter type* in **14** hits / 7 files: `Client.cpp:4458`, `Client.h:917`, `Interface\Mudang\MuDangDlg.h:15`, `Interface\OnGameNetEnviroment\OnGameNetEnviromentDlg.h:27`, `common\DevTool\DevTool.cpp:25`, `DevTool.h:29`, plus the two that include much more than `DLGPROC` (`Client.h:917`, `DevTool.h:29`). These carry `INT_PTR CALLBACK` functions and are therefore correct-by-construction once the type is `INT_PTR`. The risk is zero only if every function *passed* as a `DLGPROC` is `INT_PTR CALLBACK` — VERIFIED spot-check of `DevTool.cpp:25` and `Client.cpp:4458` shows the parameter is simply forwarded to `CreateDialog`/`DialogBoxParam`, so it type-checks.
- **`BOOL CALLBACK` — 2 hits, both in `Lib\ScreenShot\CaptureJPG.cpp:21` and `:265`** (`FindGoonzuWindowsProc`). It is an `EnumWindows`-style callback, its only call site `CaptureJPG.cpp:59` is **commented out**, and `EnumWindows` is never called elsewhere in the client. **Dead code — no fix required**, but if it is ever revived the signature is `BOOL CALLBACK(HWND, LPARAM)`, which is correct for x64.
- `SI32 CALLBACK CFontManager::EnumFamCallBack(ENUMLOGFONT*, NEWTEXTMETRIC*, SI32, LPARAM)` at `FontManager.cpp:342` / `FontManager.h:50` is the real x64 hazard of this group: `EnumFontFamilies(hdc, NULL, (FONTENUMPROC)EnumFamCallBack, (LPARAM)NULL)` at `FontManager.cpp:231`. `FONTENUMPROC` returns `int` (`SI32`), and the third parameter is `int` → OK on both bitnesses, but the `(FONTENUMPROC)` C-style cast hides the mismatch. **LIKELY fails only under `/W4`-as-error or conforming-mode; functionally OK.** Better: declare the parameter list as the SDK's `ENUMLOGFONTEX`/`NEWTEXTMETRICEX` and `LPARAM`-compatible and drop the cast.
- `WINAPI`-convention entry points are all correct: `int WINAPI WinMain` at `common\main.cpp:362`, and `LONG WINAPI TopLevelFilter` at `Main.h:62`, `GameDB.h:136`, `Libs\Common\CrashHandler.cpp:146` (exception filters return `LONG` by definition on both bitnesses).

### 4.3 The category nobody lists: non-window callbacks

| Site | Signature | x64 issue |
|---|---|---|
| `FontManager.cpp:342` | `SI32 CALLBACK …(…, SI32 siFontType, LPARAM)` | third arg should be `DWORD`; cast at `:231` is unchecked |
| `Interface\Edit.cpp:29-35` | `INPUTCONTEXT* (WINAPI * _ImmLockIMC)( HIMC );` … `UINT (WINAPI * _ImmGetIMEFileNameA)( HKL, LPSTR, UINT );` (declared at `InterfaceMgr.cpp:20-26`) | **LIKELY OK on x64** — all pointer returns, no `LONG` casts. But they are assigned through `*(FARPROC*)&_##APIName = Temp` (`InterfaceMgr\ControllerBaseDefinition.h:682-685`) — writing an 8-byte function pointer into an `extern` variable without a matching definition in a header. Linkage is fine (definition in `InterfaceMgr.cpp`), but the macro's `FARPROC` cast is a known x64 warning source. **VERIFIED not a truncation.** |
| `Interface\Edit.cpp:37-39` | `BOOL (APIENTRY * _VerQueryValueA)( const LPVOID, LPSTR, LPVOID *, PUINT ); BOOL (APIENTRY * _GetFileVersionInfoA)( LPSTR, DWORD, DWORD, LPVOID ); DWORD (APIENTRY * _GetFileVersionInfoSizeA)( LPSTR, LPDWORD );` | types match `version.lib` exactly → OK |
| `Interface\Edit.cpp:3584,3595,3610,3626,3643` | IME private-data offsets `+24`, `+3*4`, `+4`, `nOffset*4`, `1*4+1*4+6*4` into `_ImmLockIMCC(lpIC->hPrivate)` | **This is the real §4/§5 crossover.** `INPUTCONTEXT` and the IME private blocks are **not** architecture-neutral: `hPrivate` is an `HIMCC`, the payload's internal pointer fields are pointer-sized on both x86 and x64 but Windows' own layout of these undocumented blocks is built for **the bitness of IMM32**. On x64 the client gets `ImmLockIMC` from 64-bit `imm32.dll`, so the *layout is consistent within x64* and the hard-coded offsets are **LIKELY still correct** — but they are inherently fragile and must be flagged as "verify with an x64 Korean IME before release". VERIFIED: the code is guarded by an IME-version switch (`:3578` `switch(IMEID)`), not by `_WIN64`. |
| `Client\FontManager\FontManager.cpp:196,284` | `vi.dwPlatformId == VER_PLATFORM_WIN32_NT` | unchanged on x64 |

---

## 5. File formats and struct layout — THE critical one

### 5.1 The wire protocol itself is safe (VERIFIED reasoning)

`cltMsg` (`CommonLogic\MsgType.h:2955-2997`) sits inside `#pragma pack(1)` (`:2948` … `:2999`) and is:
```cpp
class cltMsg{
public:
    sPacketHeader clHead;
    union { BYTE cData[MAX_CLTMSG_DATA_SIZE]; SI32 siData32[MAX_CLTMSG_DATA_SIZE/4]; };
    cltMsg(){};                                            // line 2965 — leaves the buffer UNINITIALISED
    cltMsg(UI16 type, SI32 datasize, const BYTE* pdata);     // line 2967 — memcpy(cData,pdata,datasize)
    cltMsg(UI16 type, SI32 sidata);                          // line 2987 — siData32[0]=sidata
    SI32 GetTotalSize(){return clHead.usSize;}
    SI32 GetDataSize(){return clHead.usSize - sizeof(sPacketHeader);}
};
```
No pointers, no `size_t`, no `time_t` → **its size is identical on Win32 and x64** (the server migration's 470-struct audit implies the same for the bodies). Every body struct in the client is written as `cltMsg clMsg(GAMEMSG_…, sizeof(clinfo), (BYTE*)&clinfo)` (`PACKET(DATA)` macro at `MsgType.h:13`, e.g. `MouseOperation.cpp:245,1811,2598`, `Client-SystemNPC.cpp:1315`, `Client-Server\Client-…`). Because those structs contain only fixed-width `SI*`/`UI*`/`float` fields, `sizeof` is bitness-independent. **No wire ABI break found in the client.** The one caveat is the `cltMsg()` default constructor at `:2965` which does *not* zero `cData` — if any `sizeof(struct)` packet carries a field the sender leaves unset, the receiver already reads stack garbage today; x64 does not make it worse but it removes any accidental healing.

### 5.2 Binary-file write/read sites in the client (the audit inventory)

| File | Write site | Read site | Struct | Contains | Verdict |
|---|---|---|---|---|---|
| `Client\GZMacroAnalysis\GMA.cpp` | `:240`, `:246`, `:270`, `:276` | `:21`, `:31`, `:57`, `:63`, `:137` | `strGMAHeader_V2`, `strGMAData_V2` | `time_t t_recoredtime` | **BROKEN** — see 5.3 |
| `common\Config\config.cpp` | `:53` `fwrite(this, sizeof(cltConfig), 1, fp)` | `:68` | `cltConfig` (`config.h:10-32`) | `TCHAR FileName[128]`, `SI32 siGamma/siGameSpeed/siSoundVolume`, `DWORD Reserved[43]` — **no** pointer/`size_t`/`time_t`/handle | **SAFE** (VERIFIED field list). Note it writes `sizeof(cltConfig)` *including* the `FileName` member, and reads it back with `fread(this, sizeof(cltConfig), 1, fp)`; `FileName` is `TCHAR[FILE_NAME_SIZE]` with `FILE_NAME_SIZE = 128` (`CommonHeader.h:545`) and is *not* affected by `UNICODE` (`CharacterSet` is `MultiByte`, `Client.vcxproj:27,33`) → same size in x64 |
| `Client\ninterface\NMykey\NMykey.cpp` | `:359` `fwrite( m_siDialogKind, sizeof(m_siDialogKind), 1, fp )` | `:375`, also `NMykeyMini.cpp:207` | `SI32 m_siDialogKind[MYKEY_NUM]` (`NMykey.h:81`) | array of `SI32` | **SAFE** |
| `Lib\HashTable\Array.h` | `:115` `fwrite( m_Array, sizeof(Datatype), m_Size, fpOutFile )` | `:144` | template `Datatype` | depends on instantiation; no instantiation found in the client for a pointer/handle type | UNKNOWN-but-no-evidence — flag for review |
| `Lib\HashTable\DLinkedList.h` | `:477,482` (`int` count + `sizeof(Datatype)`) | `:512,517` | template `Datatype` | as above | UNKNOWN-but-no-evidence |
| `common\Item\ItemCommon\Item-Statistic.cpp` | `:135,136` (`stServerBackUpFileHeader` then `cltItemStatistic`) | `:164,179` | `stServerBackUpFileHeader { TCHAR szDesc[32]; SI32 siVersion; }` (`CommonHeader.h:1382-1386`) + `cltItemStatistic` | header is POD and `MultiByte` → 36 bytes on both | **SAFE header**; the body class was not fully audited — **UNKNOWN** |
| `common\Item\ItemCommon\Item-EnchantStatistic.cpp` | `:364,365` | `:387,402` | same header + `clItemEnchantStatistic` | same | SAFE header / UNKNOWN body |
| `common\Map\map-save.cpp` | `:52` `cltMapHeader`, `:74,91,105,120` raw arrays of `short`/`DWORD` | `:19,83,97,111,126` | `cltMapHeader` + raw element arrays | raw numeric arrays, no pointers | **SAFE**; and note the fix already present at `:83-84` — `(size_t)MH.MapXsize * (size_t)MH.MapYsize` — i.e. the server migration's size_t widening was applied to the *shared* map saver, which is the client's too |
| `common\Map\map.cpp` | `:195-198` | `:204-207` | `SI32`, `GEO_TEXT_LENGTH`, `UI08*` | scalars | SAFE |
| `common\Map\MapLayor\Map-Layor.cpp` | `:157,160` | `:167,168` | `DWORD*`, `UI08*` | scalars | SAFE |
| `common\Map\MapManager\MapManager.cpp` | — | `:455`, `:495` `fread(&MH / &pclMap->MH, sizeof(cltMapHeader), 1, fp)` | `cltMapHeader` | **UNKNOWN — `cltMapHeader` not audited field-by-field**; the identical `fread` exists in the *server* and survived x64, which is strong (but not conclusive) evidence it is pointer-free | LIKELY SAFE |
| `Lib\ScreenShot\CaptureJPG.cpp` | (writes an image, not a struct) | `:326-331` `time_t ltime; struct tm *today; time( &ltime ); _ftime(&tstruct);` then `StringCchPrintf(… "%03hu", tstruct.millitm)` | `time_t`, `_timeb` | **`time_t` changes from 4 to 8 bytes** — but it is only passed to `localtime()` and never written to a file. The **`%03hu` for `tstruct.millitm`** and `today->tm_*` are all `int` — the issue is that `_ftime`/`_timeb` are deprecated 32-bit-time APIs; `_timeb.millitm` is `unsigned short` (fine). **No layout write. Not a format break**, but `_ftime` is deprecated and returns millisecond resolution only on 32-bit time; recommend `_ftime64_s`/`GetLocalTime` for consistency | LIKELY SAFE |
| `Lib\CRC32\CRC32.cpp` | — | `:115` `fread(ucBuf, 1, stBufSize, pFile)` | bytes | SAFE |
| `Libs\NLib\NUtil.cpp` | — | `:26,139,226` | byte buffers | SAFE |
| `InterfaceMgr\InterfaceFile.cpp` | — | `:971` `CreateFile`, `:990` `ReadFile(hFile, &ch, 1, &dwRead, NULL)` | `TCHAR ch` | **SAFE**: `hFile` is `HANDLE` held in a local, `dwRead` is `DWORD` (correct type for `ReadFile`). No `sizeof`-of-struct. |
| `Lib\WebHTML\WebHTML.c` | — | (uses the DOM, not files) | — | no `fwrite`/`sizeof`-of-struct with pointers |
| Stale login stubs | — | `Client-SystemNPC.cpp:754-755`, `Interface\DecreePasswdDlg\DecreePasswdDlg.cpp:182-183` declare `TCHAR accountid[FILE_NAME_SIZE]` / `char password[FILE_NAME_SIZE]` | `TCHAR[]`, `char[]` | **not persisted** (no `fread`/`fwrite` on them) — VERIFIED 0 hits |

**Key finding for the inventory:** the client's *only* `fread`/`fwrite`-of-a-struct-with-`time_t` is `GMA.cpp`. There are **no** other `sizeof(struct)` binary I/O sites containing pointers, `size_t`, `HANDLE`, `HWND`, `LPARAM`, `WPARAM`, `LONG_PTR`, or a class with a vtable. The shared code (`common\`, `CommonLogic\`) that the client executes on a network path (`Server\…` and `CommonLogic\…` files are also compiled in) writes with `fwrite` only in *server-only* paths (`Server\Statistics\Statistics.cpp:390-479`), which are guarded by `_SERVER`-free `#if`s but treated as server code — the client does not call them (VERIFIED: `Statistics.cpp` is not in `Client.vcxproj`'s `ClCompile` list; `Item-Statistic.cpp` **is**).

### 5.3 The confirmed break — `strGMAHeader_V2`

```cpp
// src\GoonZuWorld\Client\GZMacroAnalysis\GMA.h:38-56
struct strGMAHeader_V2
{
    LONG      lVersion;          // :40   4 bytes
    DWORD     starttime;         // :42   4
    CHAR      szCharName[ 32 ];  // :43  32
    LONG      lLevel;            // :44   4
    time_t    t_recoredtime;     // :46  ** 4 on Win32, 8 on x64 **
    CHAR      szIP[ 32 ];        // :47
    CHAR      szServerName[ 16 ];// :48
    LONG      lPersonID;         // :49
    CHAR      szAccountID[ 32 ]; // :50
    CHAR      szMapName[ 32 ];   // :51
    LONG      lmapx;             // :52
    LONG      lmapy;             // :53
    LONG      lTotalDataNum;     // :55
};
```
The write site copies the whole header with `sizeof`:
```cpp
// GMA.cpp:268-270  (WriteGMAFile_V2)
memcpy( &header, &m_header, sizeof( strGMAHeader_V2 ) );
if( fwrite( &header, sizeof( header ), 1, fp ) == 0 )  return FALSE;
```
and the read site:
```cpp
// GMA.cpp:57
if( ( fread( &header, sizeof( header ), 1, fp ) ) == 0 )  return FALSE;
memcpy( &m_header, &header, sizeof( strGMAHeader_V2 ) );    // :59
```

Layout under MSVC's default 8-byte packing (computed from the field list above; the `time_t` members are the only bitness-dependent ones):

| Field | Win32 offset | Win32 size | x64 offset | x64 size |
|---|---|---|---|---|
| `lVersion` | 0 | 4 | 0 | 4 |
| `starttime` | 4 | 4 | 4 | 4 |
| `szCharName[32]` | 8 | 32 | 8 | 32 |
| `lLevel` | 40 | 4 | 40 | 4 |
| `t_recoredtime` | **44** | **4** | **48** | **8** *(padded to an 8-byte boundary)* |
| `szIP[32]` | **48** | 32 | **56** | 32 |
| `szServerName[16]` | 80 | 16 | 88 | 16 |
| `lPersonID` | 96 | 4 | 104 | 4 |
| `szAccountID[32]` | 104 | 32 | 112 | 32 |
| `szMapName[32]` | 136 | 32 | 144 | 32 |
| `lmapx` | 168 | 4 | 176 | 4 |
| `lmapy` | 172 | 4 | 180 | 4 |
| `lTotalDataNum` | **176** | 4 | **184** | 4 |
| **`sizeof`** | — | **184** *(last member ends 180, padded to 4 → 184)* | — | **192** *(last member ends 188, padded to 8 → 192)* |

Every field from `szIP` onward shifts **+8 bytes** on x64, and the total grows by 8. The write site sends 192 bytes and the reader seeks 192 bytes per header; a Win32 client reading an x64 file (or vice versa) misaligns **every record after the header by 8 bytes as well**, because the data records follow the header at `sizeof(header)` (`GMA.cpp:63`, `:276`).

**The dangerous part is not the header itself, it is what the reader does with `lTotalDataNum`** (`GMA.cpp:63`):
```cpp
if( ( fread( data, sizeof( strGMAData_V2 ), m_header.lTotalDataNum, fp ) ) != m_header.lTotalDataNum )
```
`data = new strGMAData_V2[MAX_GMA_DATANUM_V2]` (`:61`) with `MAX_GMA_DATANUM_V2 == 6000` (`GMA.h:11`). A misaligned header gives a **negative or huge** `lTotalDataNum`; a negative value converts to a huge `size_t` element count → **heap overwrite**. `m_gmadata` is a 6000-entry inline array (`GMA.h:67`, 8 bytes each = 48 KB inside `cltGMA`), so the overrun is into an object member, not the heap — but `data` is a *heap* buffer of exactly 6000 entries, so the `fread` writes past it. **This is a memory-corruption bug**, not just a compatibility break: an x64 client reading a Win32-authored `.gma` (or vice versa) can be attacked via a crafted file.

**Fix (do this before anything else):** do not rely on `time_t` at all — pin the field. Either

```cpp
// GMA.h
#if defined(_WIN64)
#  error "strGMAHeader_V2 is 4-byte-time_t; do not build until t_recoredtime is pinned"
#endif
```
as an interim guard, or the correct fix:
```cpp
struct strGMAHeader_V2
{
    LONG   lVersion;
    DWORD  starttime;
    CHAR   szCharName[32];
    LONG   lLevel;
    __time32_t t_recoredtime;   // pinned 4-byte time; replace time_t
    CHAR   szIP[32];
    CHAR   szServerName[16];
    LONG   lPersonID;
    CHAR   szAccountID[32];
    CHAR   szMapName[32];
    LONG   lmapx, lmapy, lTotalDataNum;
};
static_assert(sizeof(strGMAHeader_V2) == 184, "GMA header must stay byte-identical across bitness");
```
and change `SetHeader_V2`'s parameter (`GMA.h:86`, `GMA.cpp:99`) from `time_t` to `__time32_t`, casting at the call site. Then add a **read-side guard** before `fread` at `GMA.cpp:63`: `if (m_header.lTotalDataNum < 0 || m_header.lTotalDataNum > MAX_GMA_DATANUM_V2) return FALSE;` — this is independently a bug today (the V1 path at `GMA.cpp:31` does the same unchecked `new`/`fread`, and `MAX_GMA_DATANUM_V1 == 6000`).

The `.gma` file is a *macro recorder* replay file (`GMA_ACTION_TYPE_MOUSEMOVE`, `MouseOperation.cpp:238` → `m_pclGMA->Write("goonzu.gma")` at `:240`), uploaded to the server for anti-bot analysis (`Client\Client-System`/`Client-Server` request `GAMEMSG_REQUEST_RECORD_ACTION_FINISHED` — `MouseOperation.cpp:242-246`). So the server side **reads `.gma` files authored by clients**; once clients are a mix of Win32 and x64, the server must accept both layouts (or the file needs a version bump).

### 5.4 `%hu` / format hazards around the same file

`CaptureJPG.cpp:331` - `_ftime(&tstruct)` then `%03hu` with `tstruct.millitm` (`unsigned short`) is type-correct on x64, but `_ftime` + `struct _timeb` is the **32-bit-time** variant: `time_t` is 8 bytes on x64 while `_timeb` still stores `time_t` as `__time32_t`. On x64 `time(&ltime)` writes 8 bytes into an 8-byte `time_t` (fine) and `_ftime(&tstruct)` fills `_timeb` whose `.time` is 32-bit. The **comparison is never made**, so no bug — but the mixed granularity is a maintenance landmine and `_ftime` will warn as deprecated (`_CRT_SECURE_NO_WARNINGS` is defined, `Client.vcxproj:60,92`).

### 5.5 Other `time_t` sites in the client (all non-persisted)

- `Client\ninterface\nprivatechatdlg\NPrivateChatDlg.cpp:592` — locale time formatting, no persistence.
- `Lib\ScreenShot\CaptureJPG.cpp:326` — see above.
- Server-side `Server\Server-GameMaster.cpp:4183`, `Server\GZFtpMgr\GZFtpMgr.cpp:131,251` — **not compiled into the client**.

### 5.6 JSON / text exporters — no struct I/O, no risk

`Client.cpp:3254,3388,3485,3540,3662,3730,3822,3899,4006,4069` and `Client.cpp:7449,7629,7653` are all `fopen(…, "wt"/"rt")` text files (`makemonposdata.txt`, `itemtradeinfo.txt`, `Config/language.dat`, …). No `sizeof` of a struct. Similarly `DLGPositionSave.cpp`, `RememberWindowPosMgr.cpp`, `NSoundOnOffDlg.cpp`, `FeastEffectManager.cpp`, `music.cpp`, `NLogin.cpp`, `NSelectChar.cpp`, `CrusesFilterMgr.cpp`, `NHintDlg.cpp`, `NNPCTradeDlg.cpp` all open `"rt"/"wt"` text config files and parse with `_fgetts`/`fscanf`. **No binary struct I/O in any of them (VERIFIED).**

### 5.7 Handles stored in structs

Nothing in the client stores an `HWND`/`HANDLE` in a struct that is `fwrite`/`memcpy`'d to a file or to the wire. The 499 member-style handle declarations (across 124 client files, e.g. `Edit.cpp` 23, `ItemInventory.h` 23, `NGacha2Dlg.cpp` 15) are all live-object state — they grow from 4 to 8 bytes, which changes object sizes but never on-disk formats. **LIKELY SAFE**, but it is the reason the *endianness-free but size-dependent* stuff must be reviewed per class: e.g. `stMsgBox` (`InterfaceMgr.h:83-100`) holds `CControllerMgr *pControllerMgr` and is `memset(this,0,sizeof(stMsgBox))`-ed (no vtable, so safe — see §7).

---

## 6. Pointer truncation

### 6.1 `MAKELPARAM(GameMouseY, GameMouseX)` at `MouseOperation.cpp:238` — VERIFIED SAFE

```cpp
// MouseOperation.cpp:232-233
GameMouseX = clkey.siMouseX + MAP_TILE_XSIZE + GetScreenRX();
GameMouseY = clkey.siMouseY + MAP_TILE_YSIZE + GetScreenRY();
…
// :238
m_pclGMA->Add( GMA_ACTION_TYPE_MOUSEMOVE, MAKELPARAM( GameMouseY, GameMouseX ) );
```
Types: `cltKey.siMouseX/siMouseY` are `SI16` (`Client\Key\key.h:18-19`); `GameMouseX/GameMouseY` are declared `extern SHORT` (`Draw\Draw.cpp:79-80`, `common\mouse.cpp:11`, `common\Char\CharClient\Char-Draw.cpp:60`); `cltGMA::Add(LONG, LONG)` (`GMA.h:90`), stored as `strGMAData_V2.lParam1` (`LONG`, `GMA.h:31`). **`MAKELPARAM` here packs two 16-bit *coordinates*, not a pointer.** On x64 `LONG`/`SHORT`/`SI16` are unchanged (4/2/2 bytes), so the packed value and the stored `lParam1` keep identical meaning. **No truncation. Clean.**

### 6.2 `LOWORD`/`HIWORD`/`MAKELPARAM`/`MAKELONG` census — 186 hits over 74 files, **all on UI coordinates / dialog control IDs / stock prices**

Representative sites (VERIFIED by reading the surrounding expressions):

| Site | Value being split | Pointer-sized? |
|---|---|---|
| `InterfaceMgr\InterfaceMgr.cpp:562,582,589,805,820,839-840,880-881,924-925` | mouse `lParam` unpacked into `SI32`/`SI16` X/Y — **WM_MOUSEMOVE / WM_LBUTTONDOWN**, which carry two 16-bit coords | No |
| `MouseOperation.cpp:1753,1811,2048,2171-2172,2549,2598,2753-2754,2873-2874` | `clinvinfo.si32lParam` — a **`SI32` field of the packet struct** (`ItemInventoryBaseDefinition.h:64`), packing from/to inventory slot numbers | No (`SI32`, not a pointer) |
| `Client\Interface\NInventory\NInventory.cpp:1413,2364` | `MAKELONG(m_siSelectedIndex, Destination)` | No |
| `Client\Client.cpp:5591` `switch(LOWORD(wParam))`, `:7350,7355` `PRIMARYLANGID(LOWORD(hKeyboardLayout))` | `WM_COMMAND` ID ; `HKL` (pointer-sized but only its low word is the language) | No |
| `Interface\ServerOnStepNotifyDlg\ServerOnStepNotifyDlg.cpp:137` `SendMessage(PBM_SETRANGE, 0, MAKELPARAM(0,100))` | progress-bar range | No |
| `InterfaceMgr\Interface\ChatEdit.cpp:120`, `ComboBox.cpp:358`, `Edit.cpp:827`, `ImageStatic.cpp:187` | `(short)HIWORD(wParam)` = wheel delta | No |
| `ToolBar\ToolBar.cpp:123` `ToolBtn[i].dwData = 0` | `TBBUTTON.dwData` **is `DWORD_PTR`** — 0 is fine either way | No (value is 0) |
| `NStructureDlg\PostOffice\NPostOfficeRecvDlg.cpp:118,122,147` `pDataInfo->lParam == 0` | `cltPostOfficeRecvDataInfo::lParam` — check its type before assuming (used as a "slot used" flag; assigned from `itemdata.siParam[0]` at `:153`) | **type needs verification** — if `lParam` is `LONG` it is fine |
| `CommonLogic\CommonLogic-SetChar.cpp`, `common\Char\CharCommon\char-order.cpp`, `common\mainfunction.cpp`, `mapEdit\*` | keyboard/mouse coordinate packing | No |

Conclusions: **zero verified pointer truncations** in `LOWORD`/`HIWORD`/`MAKELPARAM`/`MAKELONG`. The 186 hits split as 12 in `MouseOperation.cpp`, 11 in `InterfaceMgr.cpp`, 18 in `mainfunction.cpp`, 17 in `mapEdit\MapEdit-SelectTerrain.Cpp`, 5 in `LoginClient.cpp`, with the rest ≤ 4 each — all coordinate/ID packers.

### 6.3 Casts of values to narrower integer types

Scan for `(DWORD)`, `(LONG)`, `(int)` applied to a member expression (excluding the known `si*`/`Width`/`Height`/count patterns) in the client yields **2 hits, both commented out**:
`Client\Interface\SearchDetailDlg\SearchDetailDlg.cpp:282` (`(SI32)wParam`), `Client\NStructureDlg\Cityhall\NAppointmentChiefDlg.cpp:238` (`(SI32)lvi.lParam`). **Both dead.** No live truncating cast of a pointer/handle was found anywhere in `src\GoonZuWorld\Client` (a dedicated scan for `(DWORD|LONG|UINT|int)*(handle member)` returns **0**).

### 6.4 `intptr`-to-`int` conversions in the shared code that lands in the client

The real x64 hygiene issue is `int` where a pointer difference or a `fread` count is meant; e.g. `Parametabox.cpp:8043,8052,8124,8133` compare `pos < (int)pHeader->dwDataSize` (a `DWORD` cast to `int` — 32-bit file field, not a pointer → safe but warns C4267). And `Lib\HashTable\Array.h:115,144` `fwrite(m_Array, sizeof(Datatype), m_Size, …)` with `m_Size` typed `int` (fine for these arrays). **Nothing in the client truncates a pointer.**

### 6.5 `MEMBER_OFFSET` macro

`Libs\NLib\NTech\sdk\nkcore\Include\NkMacroUtil.h:10` — `#define MEMBER_OFFSET(type, field) int((LONG)(LONG_PTR)&(((type *)0)->field))`. Truncates a pointer difference through `LONG`; offsets are < 2 GB, so **safe**, but it will emit C4312 under `/W4` when `LONG_PTR`→`LONG`. Prefer `(int)(intptr_t)`.

### 6.6 The `%p`-vs-32-bit format family

`CrashHandler.cpp:211` `fprintf(fp, "ExceptionAddress: 0x%p\n", exAddr)` already uses `%p`; `:217-218` (x86) and `:221-228` (x64) use `%016llX` with explicit `(unsigned long long)` casts — the **x64 branch is fully implemented** by the server migration. `:123-127` `addrFmtLine/addrFmtNoLine` switch `%016llX`/`%08llX` on `_M_X64` and cast through `unsigned long long`. **Clean.** This file is shared (`Client.vcxproj:131` compiles `..\Libs\Common\CrashHandler.cpp`), so the client inherits the already-corrected code.

---

## 7. `ZeroMemory(this, …)` and vtables

### 7.1 Counts (VERIFIED)

Scanning all 2,843 sources: **1,442** live `ZeroMemory(this, …)` sites across `src`, of which the client-relevant subtrees are: `Client` (a handful in `GMA.cpp:5,85,101,179`, `InterfaceMgr.h:98`, `Interface\…\*.h`), `common`, `CommonLogic`, `Server\GameDBCore` (the bulk — DB message structs), `Lib\HashTable`, etc. ****0 pointers**, though: none of the *client-compiled* files calls `ZeroMemory(this, …)` on a class with a vtable** — see §7.2.

### 7.2 Cross-reference: `ZeroMemory(this, sizeof(<Class>))` × class-has-virtual — **0 confirmed hazards**

The cross-reference script resolved every `ZeroMemory(this, sizeof(Class))` / `memset(this, 0, sizeof(Class))` in the tree against the class body and its depth-1 `virtual` methods. The **closest hits were all false positives of the naive parser** and each was re-read:

| Site | Class | Actual class members | vtable? |
|---|---|---|---|
| `common\PersonInfo.cpp:194` | `cltSummonInfo` | POD | **No** — the naive index matched an unrelated `virtual` line in `NEquipWindow.h:21` (the class name was a substring of a *forward-declared* type). VERIFIED: `cltSummonInfo` has no `virtual` |
| `common\Item\ItemCommon\ItemUnit.cpp:389,398,413,428,442,455,470,485,501,514,530,541,558,575,592,606,622` and `ItemUnit.h:1315,1342` | `cltItem` | member list at `ItemUnit.h:1260-1310`: `SI16 siUnique; SI16 siItemNum; UI08 uiDateYear…; SI16 siPalette; SI08 siUseCrystalNum; cltCrystalItem cltItemCrytal[MAX_CRYSTAL_NUM];` — **no `virtual`** in the class body | **No** |
| `common\SystemNPC\SystemNPC.cpp:37` | `cltSystemNPC` | `SystemNPC.h:65-91` — eleven `SI*` fields, no `virtual` | **No** |
| `CommonLogic\DormancyAccountSystem\DormancyInfo.cpp:6` | `CDormancyInfo` | `DormancyInfo.h:11-52` — `_SYSTEMTIME`, `SI32`, `BOOL`, no `virtual` (destructor `~CDormancyInfo(void)` at `:28` is **not** virtual) | **No** |
| `CommonLogic\DormancyAccountSystem\DormancyEquipItem.cpp:72` | `CDormancyEquipItemMgr` | no `virtual` in its own body (the `virtual` at `DormancyEquipItemReward.h:21` belongs to `CDormancyEquipItemReward`, a different class) | **No** |
| `CommonLogic\DormancyAccountSystem\DormancyPointItem.cpp:33` | `CDormancyPointItemMgr` | same pattern vs `DormancyPointReward.h:20` | **No** |

Other `ZeroMemory(this, …)` in **pure-POD** classes (definitively safe, listed so the audit is complete): `InterfaceMgr\InterfaceMgr.h:98` `stMsgBox` (`InterfaceMgr.h:83-100`: `CControllerMgr *pControllerMgr; TCHAR[128]; TCHAR[512]; SI16; SI16;` — a **pointer** is zeroed, which is the intended behaviour and is what a vtable-free class may do), `Interface\FriendDlg\FriendAddAcceptDlg.h:25`, `PartyDlg.h:22`, `InterfaceMgr\Interface\ChatEdit.h:44`, `ComboBox.h:24`, `Edit.h:31`, `List.h:35,76`, `ListView.h:33`, `Tree.h:27`, `ItemInventoryBaseDefinition.h:78`, `ncharstatus\NCharStatus.h:88`, `nchatbardlg\NChatBarDlg.h:69`, …, and `Libs\NLib\NDataLoader.cpp:24,490`, `TSpr.cpp:11,131`, `NkDisk.h:85`, `Server\ServerEvent\ServerEvent_Rank_Record.h:16,49,82`, `SummonTransformManager.h:10,32`, `ItemUnit.h:491` (`cltMoveItemInfo` — `UI16 uiFrom; UI16 uiTo;`, no virtual).

**Result: the client has zero `ZeroMemory(this, …)`-on-vtable hazards.** There are 226 `virtual` occurrences in `Client` and 221 in `common`+`CommonLogic` (e.g. `Client.h:686` `virtual ~cltClient()`, `FeastEffect.h:68-70` pure virtuals, `Dormancy*Reward.h`), but they are **not** the classes that are zeroed. Note this is not luck with certainty for every future class: `CFeastEffect` (`FeastEffect.h:46,68-70`) and the `CNServerEvent_*` types are virtual and *could* be zeroed if someone adds a `ZeroMemory(this,…)` — worth a CI grep rule that forbids `ZeroMemory(this` in files declaring `virtual`.

### 7.3 The near-miss that is *not* a vtable issue but is the same shape

`common\Config\config.cpp:16` — `ZeroMemory(this, sizeof(cltConfig))` inside the `cltConfig` constructor. `cltConfig` is a POD (`config.h:10-32`) so the vptr is intact, **but** the zeroing happens after the class is fully constructed and wipes nothing dangerous here; however it is the pattern that, applied to any class with `virtual` (e.g. `cltClient`, `CFeastEffect`, `CNServerEvent_*`), would wipe the vptr on x64 *and* on x86 — this is an equal-opportunity bug, not an x64 one. The x64-specific variant is exactly what the task lists: on x64 the vptr is 8 bytes at offset 0, and a `ZeroMemory(this, sizeof(Class))` writes a **null** over it, turning the next virtual call into `call [null]`. No such site exists; keep it that way.

---

## 8. Recommended migration order

Each step should end in a **successful x64 build and a playable client**, so failures localise. The order is by "cheapest to prove" → "most expensive to prove".

**Step 0 — make the project able to try.** Add `Debug|x64` / `Release|x64` `ProjectConfiguration` + `PropertyGroup` + `ItemDefinitionGroup` entries to `GoonZuWorld_Client.vcxproj` (mirror `GoonZuWorld_Server.vcxproj:14-215`), and add the client GUID `{A4B8E2C1-3F9A-4D71-9E20-8B5D4A1F9C3E}` to `src\GoonZuServer.sln` — **it is currently absent from the solution entirely** (VERIFIED: `src\GoonZuServer.sln` has 6 projects and no client GUID), so the x64 solution configurations cannot build it as-is. Do **not** touch `build.ps1:107-108` (`$clientPlat = "Win32"`) until step 8.

**Step 1 — pre-flight, no code change.** Add an `#error`/`static_assert` net:
- `GMA.h`: `static_assert(sizeof(strGMAHeader_V2) == 184, …)` (fix the struct first, §5.3).
- a CI grep for `__asm` outside `_M_IX86` guards; for `ZeroMemory(this` in files declaring `virtual`; for `SetWindowLong(` / `GWL_WNDPROC` / `GWL_USERDATA` / `GWL_HWNDPARENT`.

**Step 2 — the silent-corruption blocker (§5).** Pin `t_recoredtime` to `__time32_t` and `static_assert` the header size; add the `lTotalDataNum` bounds check at `GMA.cpp:63` (and `:31`). Do this **before** any x64 binary exists, because a mixed estate of Win32/x64 clients makes the server's `.gma` ingestion inconsistent.

**Step 3 — the library swap (§3).** In one commit: change `Lib\x86` → `Lib\x64` (`Client.vcxproj:82,114`); add the four `SetWindowLongPtr`/`GWLP_` fixes (§4.1); add `UnzipX64.cpp` to `ClCompile` and drop `zlibstat.lib`; decide `ijl15` (WIC rewrite or drop — the `_WIN64` guard already drops it); decide sound (x64 OpenAL/ogg/vorbis or `_WIN64`-off — **make the decision explicit**, do not let the server's guard silently kill BGM). Expect `LNK2019`s — resolve them one by one, each is a library that needs an x64 build.

**Step 4 — `WebHTML.c` (§3, §1).** Change the project item for `Lib\WebHTML\WebHTML.c` from `.c` to `.cpp` **or** add `<CompileAs>CompileAsCpp</CompileAs>`: the file already uses `GetWindowLongPtr`/`SetWindowLongPtr`/`LONG_PTR` (`WebHTML.c:110,1578,1586,1621,1760,1881,1964,2094,2192,2239`) which are not available in C mode on x64 with strict SDK headers. Its `_MSC_VER` guard (`WebHTML.c:28`) and the `Shared` data segment pragma (`:29-30`) also need review — `#pragma data_seg("Shared")` with a `/section:Shared,rws` linker requirement is documented at `:32-39` and **is not configured** in the project; on x64 that link-step may fail or (worse) silently give per-process data.

**Step 5 — the graphics blitters (§1).** x64 turns 96 `__asm` blocks off and turns 17 files' C++ fallbacks on. Run both builds side by side on the same map and screenshot; any pixel diff is a bug in the fallback. `PutSpr16SA/ST` need a manual inversion review (`#ifdef` vs `#ifndef` at `:22-23`,`:294-318`).

**Step 6 — the IME/Composition and `EnumFontFamilies` callbacks (§4.3).** `Edit.cpp:3420-3702` unpacks IME private data by hard-coded byte offsets; verify on an x64 Korean/Chinese IME that composition text still renders (`bUnicodeIme` paths at `:3589,3602`). `FontManager.cpp:231,342` should drop the `(FONTENUMPROC)` cast.

**Step 7 — the 470-struct wire re-verification.** Even though `cltMsg` is byte-stable, re-run the server's 470-struct pointer/vtable audit against the *client* build's `sizeof`s — the client compiles a different set of `CommonLogic` files than the server does (e.g. `DormancyPointRewardClient.cpp`, `CBattleRoyalClient.cpp`, `Server_PartyMatchingMgr.cpp` are in `Client.vcxproj`), so a struct only the client instantiates could carry a `time_t`/pointer and break `sizeof` without the server's audit having seen it.

**Step 8 — build script & deploy.** `build.ps1:108` `$clientPlat = "Win32"` → drive from `$Platform` like the server's `:107`; `Test-StaticLibsExist` (`:35-39`) already has the x64 paths for `NkCommon`/`NStatistics`/`lua513`. `runtime\Client` currently holds only `Goonzu_Client.exe`/`.pdb` — the x64 build will need the x64 `OpenAL32.dll` (and any other runtime DLL) deployed; `Copy-ClientToPlayDir` (`:121-135`) copies just the exe.

**Step 9 — the x64 natives paired with x64-only prebuilts (`PorteAuth` / `XInNetwork` / `XPlatform` / `XStream` / `XSystem`).** `src\GoonZuWorld` contains 10 `.dll` files (5 × x86 + 5 × `…D.dll` debug) — **none are x64** (VERIFIED directory listing: `PorteAuthForClient.dll`, `PorteAuthForClientD.dll`, `PorteAuthForSvr.dll`, `PorteAuthForSvrD.dll`, `XInNetwork.dll`, `XInNetworkD.dll`, `XPlatform.dll`, `XPlatformD.dll`, `XStream.dll`, `XStreamD.dll`, `XSystem.dll`, `XSystemD.dll`). The code paths that call the auth DLL are `NHNCHINA`-only (`HanAuth_Lib_HanReportSendPosLog_Client_NHNCHINA` — 6 client call sites, `Client-System.cpp:2875`, `Client-WinMain.cpp:263,285,382`, `Client-Winsock.cpp:295`, `NLogin.cpp:621` comment) and are compiled out for the `_ENGLISH` build (`Client.vcxproj:60,92`), so **likely dead for this private server** — confirm before spending effort, but they are the last trap when someone flips to `_NHNCHINA`.

---

## 9. What the server migration already solved that can be copied

| Server fix (`51ee24f`) | Where it already sits, reusable by the client | Client action |
|---|---|---|
| IOCP key truncation (`ITZNetIOCP.cpp` `PULONG_PTR`/`ULONG_PTR`) | `src\Libs\ITZNetLib\ITZNetIOCP.cpp:120` `GetQueuedCompletionStatus(…, (PULONG_PTR)&pSession, …)`, `:256` `CreateIoCompletionPort(…, (ULONG_PTR)pSession, 0)` | **Nothing to do — the client builds `ITZNetLib` but never the IOCP path.** VERIFIED: `ITZNetIOCP.cpp` is absent from `Client.vcxproj` and `Client` has 0 references to `ITZNetIOCP`/`iocp`. If it is later added, it is already x64-clean. |
| ODBC `SQLLEN`/`SQLULEN` widening | `src\Libs\RichODBC\ODBC\` | **Nothing to do — the client compiles no ODBC code.** `odbc32.lib`/`odbccp32.lib` are **not** in the client's `AdditionalDependencies`; only the server's (`GoonZuWorld_Server.vcxproj:121,153,185,215`). `RichODBC.h` is reachable via `AdditionalIncludeDirectories:../Libs/RichODBC/ODBC` (`Client.vcxproj:61,93`) but **no client `.cpp` includes it** (0 `#include "RichODBC.h"` hits). |
| `__rdtsc()` in `NProfile.cpp` | `src\Libs\NLib\NProfile.cpp:32-34` — **already in the tree and already compiled into the client** (`Client.vcxproj:1336`) | **Nothing to do.** |
| `_GRAPHICS_ASMCODE` guard + `PutZpr16 #ifdef` fix + fallbacks | `Graphics.h:9-11` guard is already `_M_IX86`; the fallbacks exist in 17 files; `PutSpr16SA/ST`'s inversion is **partly** fixed (see §1.2) | **Verify the C++ fallbacks** — this is the client's biggest *unknown*, not its biggest *fix*. |
| 14 `SetWindowLongPtr` sites | Client has **5 live non-Ptr sites** (2 files) + `ResidenceCheck.cpp:46` already correct | Apply the same `SetWindowLongPtr`/`GWLP_WNDPROC` transform to `PartyDlg.cpp:162,316` and `ResidentsChatDlg.cpp:141,214`. |
| 493 `BOOL`→`INT_PTR` dialog procs | The client is **already 259/259 `INT_PTR CALLBACK`** + 27 `LRESULT CALLBACK`; the only `BOOL CALLBACK` is dead (`CaptureJPG.cpp:21,265`, `EnumWindows` call commented at `:59`) | **Nothing to do** (spot-check only). |
| `Set/GetWindowLong` on Win64 → `…Ptr` | as above | see row above |
| Guard x86-only prebuilts on `_SERVER`/`_WIN64` | `CaptureJPG.cpp:15,202`, `SoundMgr.cpp:5`, `SoundObj.cpp:4`, `OggObj.cpp:5`, `SoundMgr.h:19`, `CommonHeader.h:59` | **Copy the guards for `ijl15`; do NOT copy for sound** (the client wants sound — needs x64 libs, §3.5). For `NkCommon`, remove the auto-link dependence and fix `NkStdAllocator.cpp:73,95`'s `sizeof(size_t)==4`. |
| `UnzipX64.cpp` replacing `zlibstat.lib` | `src\Libs\Unzip\UnzipX64.cpp` is in the repo (6 `fread`s, portable, no asm) but **not** in the client project | Add it to `ClCompile`, remove `zlibstat.lib` from `:83`/`:115`. |
| x64 platform configs in `GoonZuWorld_Server`, `GameDBCore`, static libs, sln | All three referenced libs (`NkCommon`, `NStatistics`, `lua513`, and also `ITZNetLib`, `NLib`) **have working x64 configs already**; only `GoonZuWorld_Client` and `LuminaryLauncher` lack them | Copy the server's `ItemDefinitionGroup` pattern; note `NkCommon.vcxproj:82` outputs to `sdk\nkcore\lib\x64\debug\` and **no `lib\x64\debug\` directory exists** — only `lib\x64\release\` (which holds the x64 `NkCommon.lib`). A Debug|x64 client build would regenerate it; a Release|x64 build finds the prebuilt one. |
| `build.ps1` x64 default + `/v1/health` arch field | `build.ps1:32,35-39,107`; `AdminControlServer.cpp:278` (`"arch"` — server only) | The script half is ready (`Test-StaticLibsExist` already takes an x64 path for `NkCommon`); `:108` `$clientPlat = "Win32"` is the one line to change, and `Copy-ClientToPlayDir` (`:121-135`) must also copy the x64 runtime DLLs. |
| CrashHandler x64 stack walk/register dump | `src\Libs\Common\CrashHandler.cpp:81-97,122-128,215-228` | \*\*Nothing to do — the client compiles this file (`Client.vcxproj:131`) and the x64 branches are implemented. |

---

## Appendix — how each number was obtained

| Claim | Evidence |
|---|---|
| 2,843 non-empty sources under `src`; 1,392 `.cpp/.h` in `Client`; 1,399 counting empty files | `live_sources()` walk |
| 99 `__asm`-family hits / 96 in `Lib`+`Libs\NLib` | regex `^\s*(__asm\|_asm)\b` over comment-stripped text |
| 0 asm in `Client`, `common`, `CommonLogic`, `Sound`, `ITZNetLib`, `NStatistics` | same scan, per-subtree |
| `_GRAPHICS_ASMCODE` = 0 project/props/targets hits | `Select-String` over every `*.vcxproj,*.props,*.targets` |
| 5 live `Set/GetWindowLong` (non-Ptr) / 17 incl. comments / 3 `…Ptr` sites | comment-stripped scan for `\b(Get\|Set)WindowLong(…)\s*\(` and `…Ptr` |
| 259 `INT_PTR CALLBACK`, 27 `LRESULT CALLBACK`, 0 `static BOOL CALLBACK`, 0 `BOOL PASCAL`, 0 `BOOL __stdcall` | pattern scan over `src` |
| Library machine types | COFF archive header parse of every `.lib` under `src` |
| 1,442 `ZeroMemory(this, …)`; 0 on a vtable class | comment-stripped scan + class-body parser with depth-1 `virtual` detection, false positives re-read |
| 186 `LOWORD`/`HIWORD`/`MAKELPARAM`/`MAKELONG` hits / 74 files | comment-stripped scan |
| 8 `time_t` hits (2 client-relevant) | `\btime_t\b` scan |
| `.gma` layout arithmetic | field list at `GMA.h:38-56` |

*Nothing in this document was inferred from a build or from running the client; every mechanism cites the source line it was read from. Anything marked LIKELY/UNKNOWN needs a build (or a device test, for the IME and graphics paths) to settle.*
