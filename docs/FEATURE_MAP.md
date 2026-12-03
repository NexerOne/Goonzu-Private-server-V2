# FEATURE MAP

> **Unified Architecture Note (`feat/unified-server`):** Following Milestones 1–6, the 7 standalone legacy server daemons (`FrontServer`, `AuthServer`, `AccountDBManager`, `GameDBManager`, `LogDBManager`, `MasterServer`, `ServerAgent`) were decommissioned and absorbed into a single native **x64** process (`Goonzu_Server.exe`) via `GoonZuWorld/Server/Unified/` (`FrontGateway`, `AuthService`, `AccountDBPool`, `PasswordHash`, `AdminHttpServer`, `InProcessDBBus`, `GameDBCore.lib`). Client <-> server traffic enforces ephemeral **ECDH P-256 + HKDF-SHA256 + AES-256-GCM** wire encryption, and account credentials use **PBKDF2-HMAC-SHA256**. Only the shared wire-protocol headers (`FrontMsg.h`, `WorldList.h`, `AuthMsg.h`, `MasterMsg.h`, `ServerInfo.h`) remain under the old server folders for `GoonZuWorld` compilation. The legacy baseline inventory below reflects the original `main` @ `4edc01e` snapshot.

Fast lookup index of every feature area in `src/`, generated from the working tree
(`main` @ `4edc01e`, 3,701 source files).

**How "live" is defined:** a source file counts as live when it appears in
`<ClCompile>` / `<ClInclude>` (or legacy `<File>` / `RelativePath` for `.vcproj`) of one of the
**34** project files under `src/`. It means *a project compiles it* -- not that it runs.

---

## At a glance

| | Files | Lines |
|---|---|---|
| **Live** (compiled by some project) | **2,865** | **1,063,865** |
| Dead (no project references it) | 836 | 196,287 |
| **Total under `src/`** | **3,701** | **1,260,152** |

| Protocol / code surface | Count |
|---|---|
| `GAMEMSG_*` game messages (Client <-> Server) | **1,651** |
| `DBMSG_*` database messages | **1,407** |
| `SRVAL_*` server response values | **875** |
| `MAPINDEX_*` map identifiers | **36** |
| `DBSELECT_*` DB select kinds | **6** |
| Classes / structs | **4,713** |
| -- manager-style (`*Manager`/`*Mgr`/`*Process`/`*System`) | **222** |
| Runtime data catalogs under `runtime/GameServer/` | **2,908** |

---

## Features by folder

| Feature area | Live | Dead | Lines |
|---|---|---|---|
| `GoonZuWorld/Client/` | 1319 | 143 | 445,119 |
| `GoonZuWorld/common/` | 353 | 14 | 213,692 |
| `GoonZuWorld/Server/` | 218 | 1 | 154,058 |
| `GoonZuWorld/CommonLogic/` | 339 | 5 | 94,547 |
| `DBManager/GameDBManager_World/` | 134 | 1 | 80,544 |
| `GoonZuWorld/Lib/` | 95 | 16 | 40,322 |
| `DLGEditorS/DIALOGEDITOR/` | 0 | 81 | 29,546 |
| `NLib/NTech/` | 85 | 89 | 27,304 |
| `AdminSystem/GMTOOL/` | 0 | 81 | 19,025 |
| `CharactorCombination/NGraphics/` | 0 | 25 | 18,414 |
| `NLib/lua/` | 52 | 3 | 16,957 |
| `GoonzuUserlog/GoonzuUserlog/` | 0 | 76 | 15,377 |
| `PATCH/` | 1 | 40 | 10,779 |
| `NLib/` | 56 | 0 | 9,857 |
| `CharactorCombination/graphic/` | 0 | 10 | 7,406 |
| `NetworkLib/ITZNetLib/` | 50 | 0 | 6,277 |
| `AdminSystem/MasterServer/` | 20 | 1 | 5,998 |
| `AdminSystem/GoonZuMC/` | 0 | 33 | 5,874 |
| `GoonZuWorld/` | 2 | 12 | 4,783 |
| `CharactorCombination/` | 0 | 25 | 4,635 |
| `Server/AuthServer/` | 19 | 0 | 4,053 |
| `Server/FrontServer/` | 15 | 0 | 3,906 |
| `GoonZuWorld/GMSystem/` | 8 | 0 | 3,417 |
| `Server/GlobalTradeServer/` | 0 | 19 | 3,158 |
| `DLGEditorS/` | 0 | 19 | 2,901 |
| `AdminSystem/GLogClient/` | 0 | 21 | 2,751 |
| `GoonZuWorld/mapEdit/` | 8 | 0 | 2,273 |
| `DBManager/AccountDBManager/` | 9 | 0 | 2,237 |
| `GoonZuWorld/Apex/` | 6 | 0 | 2,053 |
| `DBManager/LogDBManager/` | 6 | 1 | 2,039 |
| `CryptTool/` | 0 | 11 | 1,812 |
| `CharactorCombination/NUtil/` | 0 | 12 | 1,714 |
| `NConvert/` | 0 | 12 | 1,571 |
| `DLGEditorS/DOCKINGBAR/` | 0 | 4 | 1,533 |
| `GoonZuWorld/BugTrap/` | 4 | 0 | 1,428 |
| `MapTileDiv/MapTileDiv/` | 0 | 12 | 1,321 |
| `AdminSystem/ServerAgent/` | 9 | 0 | 1,161 |
| `Tools/PatchTool/` | 0 | 7 | 1,133 |
| `RichODBC/ODBC/` | 2 | 0 | 1,039 |
| `Tools/StatisticsTool/` | 0 | 13 | 806 |
| `Tools/LuminaryLauncher/` | 2 | 0 | 757 |
| `NStatistics/` | 4 | 0 | 542 |
| `Tools/FieldObjectMerge/` | 0 | 7 | 483 |
| `NGameDataManager/LogCommand/` | 4 | 8 | 468 |
| `Tools/CCDMerge/` | 0 | 7 | 426 |
| `NetworkLib/TestServer/` | 0 | 9 | 331 |
| `DLGEditorS/TEXTMGR/` | 0 | 3 | 329 |
| `NGameDataManager/ItemGameData/` | 3 | 0 | 294 |
| `NGameDataManager/` | 2 | 0 | 287 |
| `NetworkLib/TestClientConsole/` | 0 | 1 | 273 |
| `Common/` | 1 | 1 | 260 |
| `NGameDataManager/CharGameData/` | 3 | 0 | 258 |
| `DLGEditorS/SPRFILE/` | 0 | 3 | 232 |
| `NBillServer/` | 1 | 0 | 208 |
| `NGameDataManager/QuestTypeGameData/` | 4 | 0 | 208 |
| `DBManager/GameDBTestClient/` | 0 | 3 | 207 |
| `NGameDataManager/VillageGameData/` | 3 | 0 | 201 |
| `NGameDataManager/LogReasonDescription/` | 4 | 0 | 192 |
| `NGameDataManager/LogTextTrans/` | 4 | 0 | 183 |
| `NGameDataManager/LogServerInfo/` | 4 | 0 | 178 |
| `NGameDataManager/LogDescription/` | 4 | 0 | 177 |
| `NGameDataManager/LogCommandFilter/` | 4 | 0 | 172 |
| `NGameDataManager/logcommandindex/` | 4 | 0 | 169 |
| `NGameDataManager/logcommandtype/` | 4 | 0 | 165 |
| `GB/` | 0 | 3 | 131 |
| `RichODBC/` | 0 | 1 | 124 |
| `DLGEditorS/MYDEFINE/` | 0 | 1 | 53 |
| `CharactorCombination/EtcTool/` | 0 | 2 | 24 |

---

## Subsystem ownership

| Area | Source root | Compiles into |
|---|---|---|
| GameServer (the world) | `src/GoonZuWorld/Server/` | `GoonZuWorld_Server` |
| Shared world code + logic | `src/GoonZuWorld/common/`, `src/GoonZuWorld/CommonLogic/` | **Client *and* Server** |
| Game client (UI, draw, input) | `src/GoonZuWorld/Client/` | `GoonZuWorld_Client` |
| Graphics / sound / A* | `src/GoonZuWorld/Lib/` | **Client *and* Server** |
| GM protocol | `src/GoonZuWorld/GMSystem/` | **Client *and* Server** |
| Game / Account / Log DB managers | `src/DBManager/` | 3 separate projects |
| Login + front servers | `src/Server/AuthServer/`, `src/Server/FrontServer/` | 2 separate projects |
| Base libs | `src/NLib/`, `src/NetworkLib/` | `NLib`, `ITZNetLib` |

**Shared-code warning:** `common/`, `CommonLogic/`, `Lib/` and `GMSystem/` are compiled into **both**
the Client and the Server. Any edit there needs **both** builds.

---

## GAMEMSG feature families

`GAMEMSG_*` is the Client <-> Server protocol surface, so every game feature is reachable through it.
To find a feature's code: search the message name, then look for `ServerMessageMap(...)` in
`Server/Server-Message.cpp` (which dispatches on the message id) or the matching `DoMsg_GAMEMSG_*` handler.
Directives are encoded in the name: `GAMEMSG_REQUEST_*` is Client -> Server, `GAMEMSG_RESPONSE_*` is Server -> Client.

| Family | Messages | Share |
|---|---|---|
| Economy / trade | 236 | 14.3% |
| Item / inventory | 228 | 13.8% |
| Quests / events | 206 | 12.5% |
| Other / uncategorised | 195 | 11.8% |
| Guild / party | 186 | 11.3% |
| Village / house | 164 | 9.9% |
| Character / status | 158 | 9.6% |
| Social | 86 | 5.2% |
| Login / session | 63 | 3.8% |
| Combat | 56 | 3.4% |
| Hunting / gathering | 48 | 2.9% |
| Game master / system | 25 | 1.5% |

### Representative messages per family

**Economy / trade** (236): `REQUEST_BALANCECANUSECURRENCY`, `REQUEST_BALANCECURRENCY_BUFF`, `REQUEST_BIDSTOCK`, `REQUEST_BILLPAGE_URL`, `REQUEST_BUYBIDSTOCK`, `REQUEST_BUYSTOCK`, `REQUEST_BUY_NEWMARKET`, `REQUEST_CANCELBIDSTOCK`, `REQUEST_CANCELSTOCKORDER`, `REQUEST_CHANGESTRBASEMONEY`, `REQUEST_CLOSEBANKACCOUNT`, `REQUEST_COLLECTION_INFO` ...

**Item / inventory** (228): `REPONSE_INCHUNGRY`, `REQUEST_AMBER_BOX_SELECT_ITEM_ADD`, `REQUEST_AMBER_BOX_SELECT_ITEM_GET`, `REQUEST_AMBER_BOX_SELECT_ITEM_LIST`, `REQUEST_ARTIFACT_MIXTURE`, `REQUEST_ARTIFACT_REMOVE`, `REQUEST_ARTIFACT_SLOT_CREATE`, `REQUEST_ATTENDREWARDITEM`, `REQUEST_BELONGITEM_DESTROY`, `REQUEST_BUYITEM`, `REQUEST_BUYNPC`, `REQUEST_CARRYOVER_GACHABUY` ...

**Quests / events** (206): `REQUEST_2010NEWYEAREVENT_QUESTCANCEL`, `REQUEST_ADD_QUESTION`, `REQUEST_BBB_WARPMAPQUESTION`, `REQUEST_BUFF_ROULETTE`, `REQUEST_CANCELQUEST`, `REQUEST_CARRYOVER_SELECTPRODUCT_LIST`, `REQUEST_CHAR_ROULETTE`, `REQUEST_CHECK_QUESTION`, `REQUEST_CHRISTMASEVET_ENTERFIELD`, `REQUEST_DAILYQUEST2END`, `REQUEST_DAILYQUEST2LIST`, `REQUEST_DAILYQUEST2SELECT` ...

**Other / uncategorised** (195): `END`, `GZFTP_PROTOCOL`, `REQUEST_ACCOUNTINFO`, `REQUEST_ADDCHINESEUSER`, `REQUEST_ADD_ANSWER`, `REQUEST_ADD_ANSWER_COMPLETE`, `REQUEST_ADD_ANSWER_COMPLETE_RESULT`, `REQUEST_ASKLIST`, `REQUEST_ATTEND`, `REQUEST_BBB_ALREADYRESERVED`, `REQUEST_BBB_STAGEFAIL`, `REQUEST_BBB_WAITLIST_ANSWER` ...

**Guild / party** (186): `REQUEST_APPLYFATHER`, `REQUEST_APPYLYTOPARTYJOIN`, `REQUEST_BLACKARMY_RANKINFO`, `REQUEST_CREATECOMPLETEPARTY`, `REQUEST_CREATEMYPARTY`, `REQUEST_FAMILY_ADD_FAMILY`, `REQUEST_FAMILY_CHAT`, `REQUEST_FAMILY_DEL_CHILDREN`, `REQUEST_FAMILY_GET_FAMILYINFO`, `REQUEST_FAMILY_PLUS_FAMILYEFFECT`, `REQUEST_FAMILY_WARP`, `REQUEST_FATHERAPPLYERLIST` ...

**Village / house** (164): `NOTICE_GENERALMEETING`, `REQUEST_ALLSTRCHIEFINFO`, `REQUEST_APPLYRESIDENT`, `REQUEST_APPLYRESIDENT2`, `REQUEST_BECHIEF`, `REQUEST_BERESIDENT`, `REQUEST_BUILDSTRUCTURE`, `REQUEST_CANCELRESIDENT`, `REQUEST_CHANGEHOUSECONTRACT`, `REQUEST_CHIEFINFO`, `REQUEST_DELHOUSEAPPLYER`, `REQUEST_DESTROYSTRUCTURE` ...

**Character / status** (158): `REQUEST_ADDINFO`, `REQUEST_ALLCHARINFO`, `REQUEST_BASESUMMONINFO`, `REQUEST_BLACKARMYAPPLY`, `REQUEST_BLACKARMY_WARPTOGATE`, `REQUEST_CAPTIONKINDCHANGE`, `REQUEST_CHANGEHORSE`, `REQUEST_CHANGESTATUSINFO`, `REQUEST_CHANGE_CHARKIND`, `REQUEST_CHANGE_CHARNAME`, `REQUEST_CHANGE_HORSETYPE`, `REQUEST_CHAR_NAME_CHECK` ...

**Social** (86): `REQUEST_ACCEPTSECRETCHATCHANNEL`, `REQUEST_BUYPERSONALSHOP`, `REQUEST_CHAT`, `REQUEST_CHATSET`, `REQUEST_FRIENDADD`, `REQUEST_FRIENDADDACCEPT`, `REQUEST_FRIENDADD_REJECT`, `REQUEST_FRIENDCHANGEGROUP`, `REQUEST_FRIENDCHANGEGROUPNAME`, `REQUEST_FRIENDDEL`, `REQUEST_FRIENDLIST`, `REQUEST_FRIENDMEMO` ...

**Login / session** (63): `REQUEST_APEXDATA`, `REQUEST_CANCELCANDIDATE`, `REQUEST_CANDIDATE`, `REQUEST_CANDIDATELIST`, `REQUEST_CHAR_OPTION`, `REQUEST_CHECK_ACCOUNTID`, `REQUEST_DELCANDIDATE`, `REQUEST_DELUSERCHAR`, `REQUEST_EVENTTIME_UPDATE`, `REQUEST_FAMILY_UPDATE`, `REQUEST_GENERALMEETING_ACCEPTCANDIDATE`, `REQUEST_HANAUTH_GAMERUNAUTH` ...

**Combat** (56): `REQUEST_BATTLEROYAL_MOVETOSTADIUM`, `REQUEST_BATTLEROYAL_REMAINEDTIME`, `REQUEST_CANCELDECLAREWAR`, `REQUEST_CHANGEMAGIC`, `REQUEST_DECLAREWAR`, `REQUEST_DECREASESKILLBONUS`, `REQUEST_GET_WEAPONSKILLCOST`, `REQUEST_HIT`, `REQUEST_PVPMAPWARP`, `REQUEST_PVP_FILED`, `REQUEST_PVP_LEAGUE_AGAIN_RESERVE`, `REQUEST_PVP_LEAGUE_APPLY` ...

**Hunting / gathering** (48): `REQUEST_AGRICULTUREAUTOGAIN`, `REQUEST_AUTOHUNTING`, `REQUEST_AUTOHUNTING_ASK`, `REQUEST_ENTERHUNT`, `REQUEST_FARMINGSTART`, `REQUEST_HUNTMAPWARP`, `REQUEST_HUNTMONSTERFIELDLISTADD`, `REQUEST_HUNTMONSTERFIELDLISTDEL`, `REQUEST_HUNTMONSTERIN`, `REQUEST_HUNTMONSTEROUT`, `REQUEST_MANUFACTURENPC`, `REQUEST_MINE_APPLYERLIST` ...

**Game master / system** (25): `REQUEST_AUTOMACRO_ON`, `REQUEST_CHARSERVERRTN`, `REQUEST_CHECKPROCESS`, `REQUEST_GETGAMEMASTER_SERVERINFO`, `REQUEST_HOPETOFRONT`, `REQUEST_HOPETOQUIT`, `REQUEST_RECIEVESYSTEMREWARD`, `REQUEST_SYSTEMREWARDLIST`, `RESPONSE_AUTOMACRO_CHECK`, `RESPONSE_AUTOMACRO_ON_OTHER`, `RESPONSE_CHARSERVERRTN`, `RESPONSE_CHECKPROCESS` ...

---

## Manager classes (entry point for each feature)

| Class | Defined in |
|---|---|
| `AccountDBProcess` | `AdminSystem/MasterServer/AccountDBProcess.h` (+3 more) |
| `AgentProcess` | `DBManager/AccountDBManager/AccountDB.h` (+7 more) |
| `AuthProcess` | `Server/FrontServer/AuthProcess.h` (+1 more) |
| `BillProcess` | `GoonZuWorld/Server/BillProcess/BillProcess.h` |
| `CAStarListMgr` | `GoonZuWorld/Lib/AStar/AStarListMgr.h` (+1 more) |
| `CAStarStackListMgr` | `GoonZuWorld/Lib/AStar/AStarListMgr.h` (+1 more) |
| `CArtifactRestoreManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CAttackEffectMgr` | `GoonZuWorld/Client/AttackEffect/AttackEffectMgr.h` |
| `CAutoMacroManager` | `GoonZuWorld/Client/AutoMacroMgr/clAutoMacroManager.h` |
| `CBBBEventMapManager` | `GoonZuWorld/common/BokBulBokEventMgr/BBBEventMapManager.h` |
| `CBBBWaitListManager` | `GoonZuWorld/common/BokBulBokEventMgr/BBBWaitListManager.h` |
| `CBalanceCurrencyMgr` | `GoonZuWorld/CommonLogic/BalanceCurrency/BalanceCurrencyMgr.h` (+1 more) |
| `CBattleRoyalMgr` | `GoonZuWorld/CommonLogic/BattleRoyal/CBattleRoyalMgr.h` (+1 more) |
| `CBlackWarManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CBoxItemMgr` | `GoonZuWorld/CommonLogic/BoxItemMgr/BoxItemMgr.h` (+1 more) |
| `CCCDSurfaceMgr` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CChatDataMgr` | `GoonZuWorld/Client/Interface/ChatDlg/ChatDataMgr.h` (+1 more) |
| `CChatRecvDataMgr` | `GoonZuWorld/Client/StatusBar/ChatStatusBar/ChatRecvDataMgr.h` (+1 more) |
| `CClient_BBBMgr` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CClient_PartyMatchingMgr` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CCloudMgr` | `GoonZuWorld/Client/Cloud/CloudMgr.h` |
| `CControllerMgr` | `GoonZuWorld/Client/Client.h` (+15 more) |
| `CControllerSurfaceMgr` | `GoonZuWorld/Client/InterfaceMgr/ControllerSurfaceMgr.h` |
| `CCrusesFilterMgr` | `GoonZuWorld/Client/CrusesFilterMgr/CrusesFilterMgr.h` |
| `CDailyQuest2Mgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CDailyQuest3Mgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CDailyQuestMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CDormancyBoxMgr` | `GoonZuWorld/CommonLogic/DormancyAccountSystem/DormancyBox.h` (+1 more) |
| `CDormancyEquipItemMgr` | `GoonZuWorld/CommonLogic/DormancyAccountSystem/DormancyBox.h` (+2 more) |
| `CDormancyPointItemMgr` | `GoonZuWorld/CommonLogic/DormancyAccountSystem/DormancyPointItem.h` (+1 more) |
| `CDormancyPointProcess` | `GoonZuWorld/CommonLogic/DormancyAccountSystem/DormancyPointProcess.h` (+1 more) |
| `CDormancySystem` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CDrawSequenceMgr` | `GoonZuWorld/Client/DrawSequence/DrawSequence.h` (+1 more) |
| `CEmpireManager` | `GoonZuWorld/Server/Empire/EmpireManager.h` (+1 more) |
| `CFarmingMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CFeastEffectManager` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CFireFlyMgr` | `GoonZuWorld/Client/Effect/FireFly/FireFlyMgr.h` (+1 more) |
| `CFishingMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CFocusManager` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CFontManager` | `GoonZuWorld/Client/FontManager/FontManager.h` |
| `CForeignMerchantNPCMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CFourLeafManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CGacha2Manager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CGachaManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `CHuntQuestItemMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CIceFlashMgr` | `GoonZuWorld/Client/Effect/IceFlash/IceFlashMgr.h` (+1 more) |
| `CInterfaceImgMgr` | `GoonZuWorld/Client/InterfaceMgr/InterfaceMgr.h` (+1 more) |
| `CInterfaceMgr` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CItemGodHandManager` | `GoonZuWorld/common/Item/ItemCommon/Item-GodHand.h` |
| `CItemPeriodMgr` | `GoonZuWorld/Client/Client.cpp` (+2 more) |
| `CLetterMgr` | `GoonZuWorld/Client/Interface/LetterDlg/LetterDlg.h` (+2 more) |
| `CLibListMgr` | `GoonZuWorld/Client/ninterface/NManufactureDlg/NManufactureDlg.h` (+14 more) |
| `CMagicMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `CMinDataMgr` | `GoonZuWorld/common/Char/CCD/BaseDefinition.h` (+1 more) |
| `CMiniGameManager` | `GoonZuWorld/Client/Client.h` (+2 more) |
| `CMiningMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CMinisterMgr` | `GoonZuWorld/Server/Minister/MinisterMgr.h` (+1 more) |
| `CNItemMallButtonManager` | `GoonZuWorld/Client/ninterface/nitemmallmanager/NItemMallManager.h` |
| `CNMagicBufMgr` | `GoonZuWorld/CommonLogic/MagicMgr/MagicBaseInfo.h` |
| `CNPrivateChatDlgMgr` | `GoonZuWorld/Client/Client.h` (+2 more) |
| `CNServerEvent_Manager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CNServerEvent_QuestData_Manager` | `GoonZuWorld/Server/ServerEvent/ServerEvent-Quest.h` |
| `CNcltAutoHuntingManager` | `GoonZuWorld/Client/ninterface/nautohunting/NAutoHunting.h` |
| `CNdoorsWebManager` | `GoonZuWorld/Lib/WebHTML/WebManager.h` |
| `CPVP_LeagueMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CPartyMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CPrivateTradeOrderMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CPromptMgr` | `GoonZuWorld/Client/MouseOperation/MouseOperation.cpp` (+2 more) |
| `CRPMerchantNPCMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CRacoonDodgeEventMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CRegistryMgr` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CRememberWindowPosMgr` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `CRewardItemByProbMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CRewardTypeItemByProbMgr` | `GoonZuWorld/common/Reward/RewardItemByProbMgr.h` |
| `CSeedDropMgr` | `GoonZuWorld/Client/Effect/SeedDrop/SeedDropMgr.h` |
| `CServer_BBBMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CServer_PartyMatchingMgr` | `GoonZuWorld/CommonLogic/PartyMatchingMgr/Server_PartyMatchingMgr.h` |
| `CSetItemManager` | `GoonZuWorld/common/Item/ItemCommon/cltItem.h` (+2 more) |
| `CSoundMgr` | `GoonZuWorld/Lib/Sound/SoundMgr.h` |
| `CStockDistributionMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CSystemNPCMgr` | `GoonZuWorld/Client/SystemNPCMgr/SystemNPCMgr.h` |
| `CToolsLogProcess` | `AdminSystem/MasterServer/MasterServer.h` (+1 more) |
| `CTradeMerchantNPCMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CUserManager` | `Server/AuthServer/AuthServer.h` (+1 more) |
| `CValentineBuffEventManager` | `GoonZuWorld/CommonLogic/ValentineEvent/ValentineBuffEventManager.h` (+2 more) |
| `CValentineEventClientMgr` | `GoonZuWorld/CommonLogic/ValentineEvent/ValentineEvent.h` |
| `CValentineEventMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CValentineEventProcess` | `GoonZuWorld/CommonLogic/ValentineEvent/ValentineEvent.h` (+1 more) |
| `CValentineEventServerMgr` | `GoonZuWorld/CommonLogic/ValentineEvent/ValentineEvent.h` |
| `CVoteMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CVoteStatusMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `CWaterDropMgr` | `GoonZuWorld/Client/Effect/WaterDrop/WaterDropMgr.h` |
| `CWhisperChatMgr` | `GoonZuWorld/common/WhisperChatMgr/WhisperChatMgr.h` |
| `CXSPRMgr` | `GoonZuWorld/common/Char/CCD/CharacterDrawing.h` (+1 more) |
| `DBLogProcess` | `DBManager/GameDBManager_World/DBLogProcess.h` |
| `FrontAuthProcess` | `GoonZuWorld/Server/FrontAuthProcess/FrontAuthProcess.h` |
| `GameDBProcess` | `GoonZuWorld/Server/GameDBProcess/GameDBProcess.h` |
| `ITZButtonMgr` | `NetworkLib/ITZNetLib/ITZButton2.h` |
| `ITZSessionManager` | `NetworkLib/ITZNetLib/ITZNetIOCP.h` (+4 more) |
| `LogDBProcess` | `GoonZuWorld/Server/GameDBProcess/LogDBProcess.h` |
| `NCRCFileCheckManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` |
| `NCharGameDataManager` | `NGameDataManager/CharGameData/NCharGameDataManager.h` |
| `NGameDataManager` | `NGameDataManager/NGameDataManager.h` |
| `NItemGameDataManager` | `NGameDataManager/ItemGameData/NItemGameDataManager.h` |
| `NLogCommandFilterManager` | `NGameDataManager/LogCommandFilter/NLogCommandFilterManager.h` |
| `NLogCommandIndexManager` | `NGameDataManager/logcommandindex/NLogCommandIndexManager.h` |
| `NLogCommandManager` | `NGameDataManager/LogCommand/NLogCommandManager.h` |
| `NLogCommandTypeManager` | `NGameDataManager/logcommandtype/NLogCommandTypeManager.h` |
| `NLogDescriptionManager` | `NGameDataManager/LogDescription/NLogDescriptionManager.h` |
| `NLogReasonDescriptionManager` | `NGameDataManager/LogReasonDescription/NLogReasonDescriptionManager.h` |
| `NLogServerInfoManager` | `NGameDataManager/LogServerInfo/NLogServerInfoManager.h` |
| `NLogTextTransManager` | `NGameDataManager/LogTextTrans/NLogTextTransManager.h` |
| `NProfileSystem` | `NLib/NProfile.h` |
| `NQuestTypeGameDataManager` | `NGameDataManager/QuestTypeGameData/NQuestTypeGameDataManager.h` |
| `NStrDlgManager` | `GoonZuWorld/Client/NStructureDlg/StrDlgManager/StrDlgManager.h` |
| `NTextManager` | `NLib/NTextManager.h` |
| `NTradeServerProcess` | `GoonZuWorld/Server/NTradeServerProcess/NTradeServerProcess.h` |
| `NVillageGameDataManager` | `NGameDataManager/VillageGameData/NVillageGameDataManager.h` |
| `NcltNPCRepairManager` | `GoonZuWorld/Client/ninterface/nnpcrepairdlg/NNPCRepair.h` |
| `NkFileManager` | `NLib/NTech/Src_NkCore/NkCommon/NkFileManager.h` |
| `NkMemoryManager` | `NLib/NTech/Src_NkCore/NkCommon/NkMemoryManager.h` |
| `ServerProcess` | `AdminSystem/MasterServer/MasterServer.h` (+1 more) |
| `cltAccessDenyMgr` | `GoonZuWorld/Server/IPToCountry/IPToCountry.h` |
| `cltAskManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltAttackTypeInfoManager` | `GoonZuWorld/CommonLogic/AttackType/AttackType.h` |
| `cltAutoHuntingManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltBankManager` | `GoonZuWorld/CommonLogic/Bank/Bank-Manager.h` (+2 more) |
| `cltBlackArmyManager` | `GoonZuWorld/CommonLogic/BlackArmy/BlackArmy.h` (+1 more) |
| `cltBulletManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltCandidateManager` | `GoonZuWorld/Server/Candidate/Candidate.h` |
| `cltCharAnimationManager` | `GoonZuWorld/common/Char/CharAni/CharAni.h` |
| `cltCharManager` | `GoonZuWorld/Client/NStructureDlg/StrBaseDlg/StrBaseDlg.h` (+23 more) |
| `cltChatMemberManager` | `GoonZuWorld/CommonLogic/CityHall/CityHall.h` |
| `cltCheckProcess` | `GoonZuWorld/Client/CheckProcess/CheckProcess.h` (+1 more) |
| `cltCheckProcessManager` | `GoonZuWorld/Client/CheckProcess/CheckProcess.h` |
| `cltCityHallCandidateManager` | `GoonZuWorld/CommonLogic/CityHall/CityHall.h` (+1 more) |
| `cltCityHallManager` | `GoonZuWorld/Client/NStructureDlg/Cityhall/NAppointmentChiefDlg.h` (+3 more) |
| `cltCityhallEventManager` | `GoonZuWorld/CommonLogic/CityHall/CityHall.h` |
| `cltCollectionManager` | `GoonZuWorld/CommonLogic/Collection/CollectionManager.h` (+1 more) |
| `cltCountryManager` | `GoonZuWorld/CommonLogic/CountryMgr/CountryManager.h` |
| `cltDiseaseManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltEventTimeManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+3 more) |
| `cltFatherManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltFeastManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltFieldObjectManager` | `GoonZuWorld/common/Map/FieldObject/FieldObject.h` (+1 more) |
| `cltGZFtpMgr` | `GoonZuWorld/Server/GZFtpMgr/GZFtpMgr.h` |
| `cltGameMasterManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltGameMsgRequest_CheckProcess` | `GoonZuWorld/CommonLogic/MsgType-System.h` |
| `cltGameMsgResponse_CheckProcess` | `GoonZuWorld/CommonLogic/MsgType-System.h` |
| `cltGateManager` | `GoonZuWorld/common/Map/GateManager/GateManager.h` |
| `cltGuildDungeonMgr` | `GoonZuWorld/CommonLogic/Guild/Guild-Dungeon.h` |
| `cltGuildHuntMapWarManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltGuildHuntMapWarStatMgr` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltGuildManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltGuildWarManager` | `GoonZuWorld/CommonLogic/Guild/GuildWar.h` |
| `cltGuildWarReserveManager` | `GoonZuWorld/CommonLogic/Guild/GuildWar.h` |
| `cltHelpManager` | `GoonZuWorld/Client/Client.h` (+2 more) |
| `cltHelpMgr` | `GoonZuWorld/CommonLogic/helpmgr/HelpMgr.h` |
| `cltHelperManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltHiredNPCPayManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltHorseManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltHorseMarketManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltHouseManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltHtmlDlgManager` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `cltHuntManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltIDManager` | `GoonZuWorld/Client/UnderMouseObject/UnderMouseObject.h` (+4 more) |
| `cltIPToCountryMgr` | `GoonZuWorld/Server/IPToCountry/IPToCountry.h` |
| `cltInstanceMapGateManager` | `GoonZuWorld/common/Map/GateManager/InstanceMapGateManager.h` |
| `cltItemMallButtonManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` |
| `cltItemMallManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltKeyManager` | `GoonZuWorld/Client/Key/key.h` |
| `cltKoinoboryFamilyManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltKoinoboryManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltLandManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltMacroReportedMgr` | `GoonZuWorld/Server/MacroReportedMgr/MacroReportedMgr.h` |
| `cltMapManager` | `GoonZuWorld/CommonLogic/Village/Village.h` (+2 more) |
| `cltMapTypeManager` | `GoonZuWorld/common/Map/MapManager/MapTypeManager.h` |
| `cltMarkManager` | `GoonZuWorld/Client/Client.h` (+1 more) |
| `cltMarketManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltMarriageAbilityManager` | `GoonZuWorld/CommonLogic/Marriage/MarriageManager.h` |
| `cltMarriageManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltMasterManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltMineManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltMissionGameDataManager` | `GoonZuWorld/common/Mission/MissionGameData.h` |
| `cltMonsterGroupManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+3 more) |
| `cltNVillageDetailInfoManager` | `GoonZuWorld/Client/Client.h` |
| `cltNamingQuestManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltNewMarketManager` | `GoonZuWorld/CommonLogic/Market/Market.h` (+1 more) |
| `cltNewMarket_Manager` | `GoonZuWorld/CommonLogic/CommonLogic.h` |
| `cltNewPersonNameManager` | `GoonZuWorld/common/Char/PersonNameManager/PersonNameManager.h` |
| `cltNewSelectBoxMgr` | `GoonZuWorld/Server/Server.h` (+1 more) |
| `cltNoticeManager` | `GoonZuWorld/Server/Notice/Notice.h` (+1 more) |
| `cltOrderManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltPersonNameManager` | `GoonZuWorld/common/Char/PersonNameManager/PersonNameManager.h` |
| `cltPostOfficeManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltQuestManager` | `GoonZuWorld/Client/ninterface/nquestdlg/NQuestDlg.h` (+2 more) |
| `cltRankManager` | `GoonZuWorld/Server/Rank/Rank.h` |
| `cltRealEstateMarketManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltRewardMgr` | `GoonZuWorld/Server/Server.h` (+1 more) |
| `cltSantaRaccoonManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltSchoolManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` |
| `cltSetItemAbilityManager` | `GoonZuWorld/common/Item/ItemCommon/cltItem.h` |
| `cltSkillBookManager` | `GoonZuWorld/common/Item/ItemCommon/cltItem.h` |
| `cltSkillManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+3 more) |
| `cltSmokeManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltSoulGuardMgr` | `GoonZuWorld/CommonLogic/SoulGuardMgr/SoulGuardMgr.h` |
| `cltStatisticsManager` | `GoonZuWorld/Server/Statistics/Statistics.h` (+2 more) |
| `cltStockBidderManager` | `GoonZuWorld/CommonLogic/Stock/Stock.h` |
| `cltStockManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltStockOfferingManager` | `GoonZuWorld/Server/Server.h` (+1 more) |
| `cltStockOrderManager` | `GoonZuWorld/CommonLogic/Stock/Stock.h` |
| `cltSummonHeroMarketManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltSummonMarketManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+2 more) |
| `cltSummonTransformManager` | `GoonZuWorld/Server/SummonTransformManager/SummonTransformManager.h` (+1 more) |
| `cltSystemNPCManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltTextMgr` | `GoonZuWorld/CommonLogic/TextMgr/TextMgr.h` |
| `cltTileManager` | `GoonZuWorld/common/Map/TileSet/TileSet.h` |
| `cltTradeOrderManager` | `GoonZuWorld/CommonLogic/TradeOrder/TradeOrder.h` |
| `cltVillageManager` | `GoonZuWorld/CommonLogic/Village/Village.h` (+1 more) |
| `cltWarRankManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |
| `cltWeaponSkillMasterManager` | `GoonZuWorld/common/Skill/Skill.h` |
| `cltWorldTraderManager` | `GoonZuWorld/CommonLogic/CommonLogic.h` (+1 more) |

---

## Item and economy data catalogs

`runtime/GameServer/**` holds the data the server reads at boot (item tables, quest text, NPC text).
This is **runtime data and git-ignored** (`.gitignore`: `runtime/GameServer/*`). Sizes are bytes.

| Catalog | Size |
|---|---|
| `runtime/GameServer/TextMgr/TextMgr_Text_ENG.ntx` | 1,754,382 |
| `runtime/GameServer/Data/KindInfo_SetFile.txt` | 1,114,322 |
| `runtime/GameServer/TextMgr/TextMgr_Quest_ENG.ntx` | 1,065,522 |
| `runtime/GameServer/Data/KindInfo_Create.txt` | 707,418 |
| `runtime/GameServer/Item/Data/SetItemStepInfo.txt` | 504,952 |
| `runtime/GameServer/Data/FieldObjectSetInfo.txt` | 407,662 |
| `runtime/GameServer/CharInfo/charattackinfoE.txt` | 192,566 |
| `runtime/GameServer/CharInfo/SummonAttackInfoE.txt` | 183,846 |
| `runtime/GameServer/TextMgr/TextMgr_Item_ENG.ntx` | 175,776 |
| `runtime/GameServer/Item/Data/ItemTypeBoxE.txt` | 164,480 |
| `runtime/GameServer/Data/CollectionInfo.txt` | 159,410 |
| `runtime/GameServer/Data/SoundInfo.txt` | 131,350 |
| `runtime/GameServer/Item/ItemImageList.txt` | 94,401 |
| `runtime/GameServer/Item/Data/ItemTypeHatE.txt` | 84,130 |
| `runtime/GameServer/Item/Data/ItemTypePremiumE.txt` | 82,240 |
| `runtime/GameServer/Item/Data/ItemTypeDressE.txt` | 79,656 |
| `runtime/GameServer/Item/Data/ItemTypeHealE.txt` | 78,056 |
| `runtime/GameServer/Item/Data/ItemTypeItemBoxE.txt` | 76,660 |
| `runtime/GameServer/CharInfo/SummonetcinfoE.txt` | 73,878 |
| `runtime/GameServer/Item/Data/ItemTypeRePackingPremium.txt` | 73,038 |
| `runtime/GameServer/Data/SoundInfo_Unique.txt` | 72,702 |
| `runtime/GameServer/Data/ItemTypeRePackingPremium.txt` | 72,280 |
| `runtime/GameServer/CharInfo/charetcinfoe.txt` | 71,842 |
| `runtime/GameServer/CharInfo/chariteminfoe.txt` | 67,188 |
| `runtime/GameServer/Data/TreasureEvent_RocInfo.txt` | 66,290 |
| `runtime/GameServer/Data/mapinfoE.txt` | 56,740 |
| `runtime/GameServer/Item/Data/GachaRareItemListE.txt` | 51,670 |
| `runtime/GameServer/Data/KindInfo_Unique.txt` | 48,978 |
| `runtime/GameServer/Item/Data/ItemTypeEtcE.txt` | 44,336 |
| `runtime/GameServer/Item/Data/ItemTypeMantleE.txt` | 43,484 |
| `runtime/GameServer/Data/HorseTypeInfo.txt` | 40,722 |
| `runtime/GameServer/Item/Data/ItemTypeBookE.txt` | 38,572 |
| `runtime/GameServer/Data/SoulGuardAbilityInfo.txt` | 36,598 |
| `runtime/GameServer/magic/magic_mone.txt` | 33,852 |
| `runtime/GameServer/Data/GMInfo.dat` | 31,788 |

_Plus 2,873 more files under `runtime/GameServer/`._

---

## Where to start for a given task

| Looking for... | Start at |
|---|---|
| What a packet means | `CommonLogic/MsgType.h` -> `GAMEMSG_*` -> `Server/Server-Message.cpp` `ServerMessageMap(...)` |
| A packet's handler | `Server/Server-*.cpp` (`DoMsg_GAMEMSG_*`) or `Client/Client-*.cpp` |
| A DB request | `CommonLogic/MsgType.h` `DBMSG_*` -> `DBManager/GameDBManager_World/DBMsg-*.h` |
| Item behaviour | `common/Item/ItemCommon/` (`cltItem`, `Item-Manager`, `Item-Make`, `ItemUnit`) |
| Character behaviour | `common/Char/` (`CharCommon`, `CharServer`, `CharClient`, `CharManager`) |
| Village / house / bank / market | `CommonLogic/{Village,House,Bank,Market,Mine,PostOffice}/` |
| Skills and magic | `common/Skill/`, `CommonLogic/MagicMgr/` |
| Quests and events | `common/Quest/`, `CommonLogic/{DailyQuest,Event,Feast}/` |
| A UI dialog | `Client/ninterface/N*Dlg` (current) -- `Client/Interface/*` is the dead older generation |
| Maps and tiles | `common/Map/` (`map.cpp`, `MapManager`, `TileSet`, `MapClient`, `FieldObject`) |
| Rendering | `Lib/Graphic/`, `Lib/NGraphics/`, `Char/CharClient/Char-Draw.cpp` |
| Guild | `CommonLogic/Guild/`, `Client/NStructureDlg/Guild/` |
| Party | `CommonLogic/PartyMatchingMgr`, `Client/ninterface/PartyDlg/` |
| Trading / market / stock | `CommonLogic/{Market,Stock,WorldTraderMgr,SuperMarket,SummonMarket}/` |
| Server startup and config | `Server/Server.cpp`, `common/CommonHeader.h`, `runtime/GameServer/` |

---

## Dead code (no project compiles it)

| Feature folder | Dead files |
|---|---|
| `GoonZuWorld/Client/` | 143 |
| `NLib/NTech/` | 89 |
| `AdminSystem/GMTOOL/` | 81 |
| `DLGEditorS/DIALOGEDITOR/` | 81 |
| `GoonzuUserlog/GoonzuUserlog/` | 76 |
| `AdminSystem/GoonZuMC/` | 33 |
| `CharactorCombination/NGraphics/` | 25 |
| `AdminSystem/GLogClient/` | 21 |
| `Server/GlobalTradeServer/` | 19 |
| `GoonZuWorld/Lib/` | 16 |
| `GoonZuWorld/common/` | 14 |
| `Tools/StatisticsTool/` | 13 |
| `CharactorCombination/NUtil/` | 12 |
| `MapTileDiv/MapTileDiv/` | 12 |
| `CharactorCombination/graphic/` | 10 |
| `NetworkLib/TestServer/` | 9 |
| `NGameDataManager/LogCommand/` | 8 |
| `Tools/CCDMerge/` | 7 |
| `Tools/FieldObjectMerge/` | 7 |
| `Tools/PatchTool/` | 7 |

Most of these are **tool builds** (`GMTOOL`, `DLGEditorS`, `PATCH`, `Tools/*`, `NConvert`, `MapTileDiv`) which are
live in their *own* `.vcproj` but are not part of the Client/Server build. `T1-01` already removed 160 of the
genuinely dead ones (the pre-NInterface dialog generation).

*Regenerate this file after adding or removing source files.*
