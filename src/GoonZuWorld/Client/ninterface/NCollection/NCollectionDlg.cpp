#include "NCollectionDlg.h"
#include "../../InterfaceMgr/InterfaceFile.h"
#include "../../CommonLogic/CommonLogic.h"
#include "../../CommonLogic/Msg/MsgType-Collection.h"
#include "Char/CharManager/CharManager.h"

extern cltCommonLogic* pclClient;

static void FormatTitleStats(const cltCollectionTitle* pTitle, TCHAR* pszBuf, SI32 bufLen)
{
	if (!pTitle || !pszBuf || bufLen <= 0) return;
	pszBuf[0] = 0;

	if (pTitle->siPAtk) { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("PAtk+%d "), pTitle->siPAtk); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siPDef) { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("PDef+%d "), pTitle->siPDef); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siMAtk) { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("MAtk+%d "), pTitle->siMAtk); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siMDef) { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("MDef+%d "), pTitle->siMDef); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siStr)  { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("Str+%d "), pTitle->siStr); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siDex)  { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("Dex+%d "), pTitle->siDex); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siVit)  { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("Vit+%d "), pTitle->siVit); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siMag)  { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("Mag+%d "), pTitle->siMag); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siHnd)  { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("Hnd+%d "), pTitle->siHnd); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siLuk)  { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("Luk+%d "), pTitle->siLuk); StringCchCat(pszBuf, bufLen, tmp); }
	if (pTitle->siWis)  { TCHAR tmp[32]; StringCchPrintf(tmp, 32, TEXT("Wis+%d "), pTitle->siWis); StringCchCat(pszBuf, bufLen, tmp); }
	if (pszBuf[0] == 0) StringCchCopy(pszBuf, bufLen, TEXT("Cosmetic"));
}

CNCollectionDlg::CNCollectionDlg()
{
	m_siCurrentTab = -1;
	Initialize();
}

CNCollectionDlg::~CNCollectionDlg()
{
	Destroy();
}

void CNCollectionDlg::Destroy()
{
}

void CNCollectionDlg::Create()
{
	if (IsCreate()) return;

	CInterfaceFile file;
	if (!file.LoadFile(TEXT("NInterface/Data/NCollection/DLG_NCollection.ddf"))) return;
	file.CreatePopupDialog(this, NCOLLECTION_DLG, TEXT("dialog_collection"), StaticCollectionDlgProc);

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_TOTALPOINT, this), CTRL_STATIC_TOTALPOINT, TEXT("statictext_totalpoint"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_TITLE0, this), CTRL_STATIC_TITLE0, TEXT("statictext_latesttitle_title0"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_TITLE1, this), CTRL_STATIC_TITLE1, TEXT("statictext_latesttitle_title1"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_TITLE2, this), CTRL_STATIC_TITLE2, TEXT("statictext_latesttitle_title3"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_EXPLAIN0, this), CTRL_STATIC_EXPLAIN0, TEXT("statictext_latesttitle_explain0"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_EXPLAIN1, this), CTRL_STATIC_EXPLAIN1, TEXT("statictext_latesttitle_explain1"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_EXPLAIN2, this), CTRL_STATIC_EXPLAIN2, TEXT("statictext_latesttitle_explain2"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_FLAG0, this), CTRL_STATIC_FLAG0, TEXT("statictext_latesttitle_flag0"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_FLAG1, this), CTRL_STATIC_FLAG1, TEXT("statictext_latesttitle_flag1"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_FLAG2, this), CTRL_STATIC_FLAG2, TEXT("statictext_latesttitle_flag2"));

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_CLOSE, this), CTRL_BUTTON_CLOSE, TEXT("button_close"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TITLELIST, this), CTRL_BUTTON_TITLELIST, TEXT("button_titlelist"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB_OVERVIEW, this), CTRL_BUTTON_TAB_OVERVIEW, TEXT("button_tab09"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB0, this), CTRL_BUTTON_TAB0, TEXT("button_tab00"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB1, this), CTRL_BUTTON_TAB1, TEXT("button_tab01"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB2, this), CTRL_BUTTON_TAB2, TEXT("button_tab02"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB3, this), CTRL_BUTTON_TAB3, TEXT("button_tab03"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB4, this), CTRL_BUTTON_TAB4, TEXT("button_tab05"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB5, this), CTRL_BUTTON_TAB5, TEXT("button_tab06"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB6, this), CTRL_BUTTON_TAB6, TEXT("button_tab07"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB7, this), CTRL_BUTTON_TAB7, TEXT("button_tab08"));

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(LIST, CTRL_LIST_STATE, this), CTRL_LIST_STATE, TEXT("listbox_collecte_state"));

	cltClient* pclclient = (cltClient*)pclClient;
	if (pclclient)
	{
		SI16 cx = (SI16)(MAP_TILE_XSIZE + pclclient->GetScreenRX() + (pclclient->GetScreenXSize() - 804) / 2);
		SI16 cy = (SI16)(MAP_TILE_YSIZE + pclclient->GetScreenRY() + (pclclient->GetScreenYSize() - 626) / 2);
		SetDialogPos(cx, cy, 804, 626);
	}

	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_STATE);
	if (pList)
	{
		pList->SetBorder(false);
		pList->SetBKColorUse(false);
		pList->SetShowHeader(false);
		pList->SetColumn(0, 128, TEXT("Category"));
		pList->SetColumn(1, 96, TEXT("Registered"));
		pList->SetColumn(2, 64, TEXT("Points"));
		pList->Refresh();
	}

	cltGameMsgRequest_CollectionInfo req;
	cltMsg clMsg(GAMEMSG_REQUEST_COLLECTION_INFO, sizeof(req), (BYTE*)&req);
	pclClient->SendMsgToServer((sPacketHeader*)&clMsg);

	RefreshAll();
	Show(true);
}

void CNCollectionDlg::SelectCategory(SI16 siType)
{
	m_siCurrentTab = siType;
	cltClient* pclclient = (cltClient*)pclClient;
	if (siType < 0)
	{
		if (pclclient->m_pDialog[NCOLLECTION_SUB_DLG])
			pclclient->m_pDialog[NCOLLECTION_SUB_DLG]->DeleteDialog();
		RefreshAll();
		return;
	}

	if (pclclient->m_pDialog[NCOLLECTION_SUB_DLG] == NULL)
		pclclient->CreateInterface(NCOLLECTION_SUB_DLG);

	if (pclclient->m_pDialog[NCOLLECTION_SUB_DLG])
	{
		CNCollectionSubDlg* pSub = (CNCollectionSubDlg*)pclclient->m_pDialog[NCOLLECTION_SUB_DLG];
		pSub->SetDialogPos(GetX() + 51, GetY() + 152, 704, 442);
		pSub->SetCategory(siType);
		pSub->Show(true);
	}
}

void CNCollectionDlg::RefreshAll()
{
	cltCollectionManager* pclMgr = pclClient ? pclClient->pclCollectionManager : NULL;
	cltCharCommon* pclCh = pclClient ? pclClient->pclCM->CR[1] : NULL;
	if (!pclMgr || !pclCh) return;

	SI32 totalPts = pclCh->clCollectionInfo.GetTotalPoint(pclMgr);
	CStatic* pTotal = m_InterfaceFactory.GetStatic(CTRL_STATIC_TOTALPOINT);
	if (pTotal)
	{
		TCHAR szBuf[128] = {0,};
		const cltCollectionTitle* pEq = pclMgr->GetTitle(pclCh->clCollectionInfo.siEquipTitleType, pclCh->clCollectionInfo.siEquipTitleIndex);
		const TCHAR* pszEqName = (pEq && pEq->siTitleTextNum > 0) ? GetTxtFromMgr(pEq->siTitleTextNum) : TEXT("None");
		StringCchPrintf(szBuf, 128, TEXT("Total Points: %d   |   Equipped Title: %s"), totalPts, pszEqName ? pszEqName : TEXT("None"));
		pTotal->SetText(szBuf);
	}

	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_STATE);
	if (pList)
	{
		pList->Clear();
		stListBoxItemData row;
		for (SI16 c = 0; c < COLLECTION_TYPE_MAX; ++c)
		{
			row.Init();
			row.Set(0, (TCHAR*)cltCollectionManager::GetCategoryName(c), c);
			TCHAR szReg[32], szPts[32];
			StringCchPrintf(szReg, 32, TEXT("%d / %d"), pclCh->clCollectionInfo.GetCategoryCount(pclMgr, c), pclMgr->GetCategoryTotalCount(c));
			StringCchPrintf(szPts, 32, TEXT("%d"), pclCh->clCollectionInfo.GetCategoryPoint(pclMgr, c));
			row.Set(1, szReg);
			row.Set(2, szPts);
			pList->AddItem(&row);
		}
		pList->Refresh();
	}

	const cltCollectionTitle* nextTitles[3] = {NULL, NULL, NULL};
	SI32 found = 0;
	for (SI32 i = 0; i < pclMgr->GetTitleCount() && found < 3; ++i)
	{
		const cltCollectionTitle* pT = pclMgr->GetTitleByArrayIndex(i);
		if (pT && pT->siTitleType == COLLECTION_TITLE_ALL && pT->siAchievePoint > 0 &&
			!pclMgr->IsTitleUnlocked(&pclCh->clCollectionInfo, pT->siTitleType, pT->siTitleIndex))
		{
			nextTitles[found++] = pT;
		}
	}
	for (SI32 slot = 0; slot < 3; ++slot)
	{
		CStatic* pTStatic = m_InterfaceFactory.GetStatic(CTRL_STATIC_TITLE0 + slot);
		CStatic* pEStatic = m_InterfaceFactory.GetStatic(CTRL_STATIC_EXPLAIN0 + slot);
		if (nextTitles[slot])
		{
			TCHAR szName[128], szStat[128], szDesc[160];
			const TCHAR* pszTitle = GetTxtFromMgr(nextTitles[slot]->siTitleTextNum);
			StringCchPrintf(szName, 128, TEXT("[%d pts] %s"), nextTitles[slot]->siAchievePoint, pszTitle ? pszTitle : TEXT("Title"));
			FormatTitleStats(nextTitles[slot], szStat, 128);
			StringCchPrintf(szDesc, 160, TEXT("Next Milestone - %s"), szStat);
			if (pTStatic) pTStatic->SetText(szName);
			if (pEStatic) pEStatic->SetText(szDesc);
		}
		else
		{
			if (pTStatic) pTStatic->SetText(TEXT("All Milestones Unlocked!"));
			if (pEStatic) pEStatic->SetText(TEXT("Open Titles to equip your Collection Master bonus."));
		}
	}
}

void CALLBACK CNCollectionDlg::StaticCollectionDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl)
{
	((CNCollectionDlg*)pControllerMgr)->CollectionDlgProc(nEvent, nControlID, pControl);
}

void CALLBACK CNCollectionDlg::CollectionDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl)
{
	cltClient* pclclient = (cltClient*)pclClient;
	switch (nControlID)
	{
	case COMMON_DIALOG_CLOSEBUTTON:
	case CTRL_BUTTON_CLOSE:
		if (pclclient->m_pDialog[NCOLLECTION_SUB_DLG])
			pclclient->m_pDialog[NCOLLECTION_SUB_DLG]->DeleteDialog();
		DeleteDialog();
		break;
	case CTRL_BUTTON_TITLELIST:
		if (EVENT_BUTTON_CLICKED == nEvent)
		{
			if (pclclient->m_pDialog[NCOLLECTION_TITLE_DLG] == NULL)
				pclclient->CreateInterface(NCOLLECTION_TITLE_DLG);
			else
			{
				pclclient->m_pDialog[NCOLLECTION_TITLE_DLG]->Show(true);
				((CNCollectionTitleDlg*)pclclient->m_pDialog[NCOLLECTION_TITLE_DLG])->RefreshList();
			}
		}
		break;
	case CTRL_BUTTON_TAB_OVERVIEW:
		if (EVENT_BUTTON_CLICKED == nEvent) SelectCategory(-1);
		break;
	case CTRL_LIST_STATE:
		if (EVENT_LISTBOX_ITEM_DBLCLK == nEvent)
		{
			CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_STATE);
			SI16 sel = pList ? pList->GetSelectedIndex() : -1;
			if (sel >= 0) SelectCategory((SI16)pList->GetParam(sel, 0));
		}
		break;
	default:
		if (EVENT_BUTTON_CLICKED == nEvent && nControlID >= CTRL_BUTTON_TAB0 && nControlID <= CTRL_BUTTON_TAB7)
		{
			SelectCategory((SI16)(nControlID - CTRL_BUTTON_TAB0));
		}
		break;
	}
}

CNCollectionSubDlg::CNCollectionSubDlg()
{
	m_siCategoryType = COLLECTION_TYPE_CUSHION;
	Initialize();
}

CNCollectionSubDlg::~CNCollectionSubDlg()
{
	Destroy();
}

void CNCollectionSubDlg::Destroy()
{
}

void CNCollectionSubDlg::Create()
{
	if (IsCreate()) return;

	CInterfaceFile file;
	if (!file.LoadFile(TEXT("NInterface/Data/NCollection/DLG_NCollectionSub.ddf"))) return;
	file.CreatePopupDialog(this, NCOLLECTION_SUB_DLG, TEXT("dialog_collection_sub"), StaticCollectionSubDlgProc);

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_NAME, this), CTRL_STATIC_NAME, TEXT("statictext_name"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_APPLY, this), CTRL_BUTTON_APPLY, TEXT("button_apply"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TITLELIST, this), CTRL_BUTTON_TITLELIST, TEXT("button_titlelist"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(LIST, CTRL_LIST_ITEMS, this), CTRL_LIST_ITEMS, TEXT("listbox_itemlist"));

	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_ITEMS);
	if (pList)
	{
		pList->SetBorder(false);
		pList->SetBKColorUse(false);
		pList->SetShowHeader(false);
		pList->SetColumn(0, 72, TEXT("Status"));
		pList->SetColumn(1, 198, TEXT("Item"));
		pList->SetColumn(2, 40, TEXT("Pts"));
		pList->Refresh();
	}

	RefreshList();
	Show(true);
}

void CNCollectionSubDlg::SetCategory(SI16 siType)
{
	m_siCategoryType = siType;
	RefreshList();
}

void CNCollectionSubDlg::RefreshList()
{
	cltCollectionManager* pclMgr = pclClient ? pclClient->pclCollectionManager : NULL;
	cltCharCommon* pclCh = pclClient ? pclClient->pclCM->CR[1] : NULL;
	if (!pclMgr || !pclCh) return;

	CStatic* pName = m_InterfaceFactory.GetStatic(CTRL_STATIC_NAME);
	if (pName)
	{
		TCHAR szTitle[96];
		StringCchPrintf(szTitle, 96, TEXT("%s (%d / %d)"),
			cltCollectionManager::GetCategoryName(m_siCategoryType),
			pclCh->clCollectionInfo.GetCategoryCount(pclMgr, m_siCategoryType),
			pclMgr->GetCategoryTotalCount(m_siCategoryType));
		pName->SetText(szTitle);
	}

	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_ITEMS);
	if (!pList) return;
	pList->Clear();

	stListBoxItemData row;
	SI32 total = pclMgr->GetEntryCount();
	for (SI32 i = 0; i < total; ++i)
	{
		const cltCollectionEntry* pEntry = pclMgr->GetEntryByArrayIndex(i);
		if (!pEntry || pEntry->siType != m_siCategoryType) continue;

		row.Init();
		bool bReg = pclCh->clCollectionInfo.IsRegistered(pEntry->siType, pEntry->siIndex);
		SI32 dummyPos = -1;
		SI32 canReg = bReg ? 0 : pclMgr->CheckCollectibleOnChar(pclCh, pEntry, &dummyPos);

		const TCHAR* pszStatus = bReg ? TEXT("[Done]") : (canReg > 0 ? TEXT("[Ready]") : TEXT("[Lock]"));
		COLORREF color = bReg ? RGB(40, 150, 40) : (canReg > 0 ? RGB(30, 100, 210) : RGB(110, 110, 110));

		const TCHAR* pszItemName = (pclClient->pclItemManager && pEntry->siItemUnique > 0)
			? pclClient->pclItemManager->GetName(pEntry->siItemUnique)
			: NULL;
		TCHAR szFallback[64];
		if (!pszItemName || pszItemName[0] == 0)
		{
			StringCchPrintf(szFallback, 64, TEXT("Item #%d"), pEntry->siItemUnique);
			pszItemName = szFallback;
		}
		TCHAR szPts[16];
		StringCchPrintf(szPts, 16, TEXT("+%d"), (SI32)pEntry->siPoint);

		row.Set(0, (TCHAR*)pszStatus, (SI32)pEntry->siIndex);
		row.ColumnColor[0] = color;
		row.Set(1, (TCHAR*)pszItemName, (SI32)pEntry->siType);
		row.Set(2, szPts);
		pList->AddItem(&row);
	}
	pList->Refresh();
}

void CALLBACK CNCollectionSubDlg::StaticCollectionSubDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl)
{
	((CNCollectionSubDlg*)pControllerMgr)->CollectionSubDlgProc(nEvent, nControlID, pControl);
}

void CALLBACK CNCollectionSubDlg::CollectionSubDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl)
{
	cltClient* pclclient = (cltClient*)pclClient;
	switch (nControlID)
	{
	case CTRL_BUTTON_APPLY:
		if (EVENT_BUTTON_CLICKED == nEvent)
		{
			CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_ITEMS);
			SI16 sel = pList ? pList->GetSelectedIndex() : -1;
			if (sel >= 0)
			{
				SI16 colIndex = (SI16)pList->GetParam(sel, 0);
				SI16 colType = (SI16)pList->GetParam(sel, 1);
				cltGameMsgRequest_CollectionRegister req(colType, colIndex);
				cltMsg clMsg(GAMEMSG_REQUEST_COLLECTION_REGISTER, sizeof(req), (BYTE*)&req);
				pclClient->SendMsgToServer((sPacketHeader*)&clMsg);
			}
		}
		break;
	case CTRL_BUTTON_TITLELIST:
		if (EVENT_BUTTON_CLICKED == nEvent)
		{
			if (pclclient->m_pDialog[NCOLLECTION_TITLE_DLG] == NULL)
				pclclient->CreateInterface(NCOLLECTION_TITLE_DLG);
			else
			{
				pclclient->m_pDialog[NCOLLECTION_TITLE_DLG]->Show(true);
				((CNCollectionTitleDlg*)pclclient->m_pDialog[NCOLLECTION_TITLE_DLG])->RefreshList();
			}
		}
		break;
	case CTRL_LIST_ITEMS:
		if (EVENT_LISTBOX_ITEM_DBLCLK == nEvent)
		{
			CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_ITEMS);
			SI16 sel = pList ? pList->GetSelectedIndex() : -1;
			if (sel >= 0)
			{
				SI16 colIndex = (SI16)pList->GetParam(sel, 0);
				SI16 colType = (SI16)pList->GetParam(sel, 1);
				cltGameMsgRequest_CollectionRegister req(colType, colIndex);
				cltMsg clMsg(GAMEMSG_REQUEST_COLLECTION_REGISTER, sizeof(req), (BYTE*)&req);
				pclClient->SendMsgToServer((sPacketHeader*)&clMsg);
			}
		}
		break;
	}
}

CNCollectionTitleDlg::CNCollectionTitleDlg()
{
	m_siTitleTab = COLLECTION_TITLE_ALL;
	Initialize();
}

CNCollectionTitleDlg::~CNCollectionTitleDlg()
{
	Destroy();
}

void CNCollectionTitleDlg::Destroy()
{
}

void CNCollectionTitleDlg::Create()
{
	if (IsCreate()) return;

	CInterfaceFile file;
	if (!file.LoadFile(TEXT("NInterface/Data/NCollection/DLG_NCollectionTitle.ddf"))) return;
	file.CreatePopupDialog(this, NCOLLECTION_TITLE_DLG, TEXT("dialog_collectiontitle"), StaticCollectionTitleDlgProc);

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_TITLE, this), CTRL_STATIC_TITLE, TEXT("statictext_title"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_CLOSE, this), CTRL_BUTTON_CLOSE, TEXT("button_close"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_NAMING, this), CTRL_BUTTON_NAMING, TEXT("button_naming"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TITLE, this), CTRL_BUTTON_TITLE, TEXT("button_title"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_CHANGE, this), CTRL_BUTTON_CHANGE, TEXT("button_change"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_NOTUSE, this), CTRL_BUTTON_NOTUSE, TEXT("button_notuse"));

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB_ALL, this), CTRL_BUTTON_TAB_ALL, TEXT("button_tab_08"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB0, this), CTRL_BUTTON_TAB0, TEXT("button_tab_00"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB1, this), CTRL_BUTTON_TAB1, TEXT("button_tab_01"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB2, this), CTRL_BUTTON_TAB2, TEXT("button_tab_02"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB3, this), CTRL_BUTTON_TAB3, TEXT("button_tab_03"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB4, this), CTRL_BUTTON_TAB4, TEXT("button_tab_04"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB5, this), CTRL_BUTTON_TAB5, TEXT("button_tab_05"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB6, this), CTRL_BUTTON_TAB6, TEXT("button_tab_06"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB7, this), CTRL_BUTTON_TAB7, TEXT("button_tab_07"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(LIST, CTRL_LIST_TITLES, this), CTRL_LIST_TITLES, TEXT("listbox_titlelist"));

	cltClient* pclclient = (cltClient*)pclClient;
	if (pclclient)
	{
		SI16 cx = (SI16)(MAP_TILE_XSIZE + pclclient->GetScreenRX() + (pclclient->GetScreenXSize() - 804) / 2);
		SI16 cy = (SI16)(MAP_TILE_YSIZE + pclclient->GetScreenRY() + (pclclient->GetScreenYSize() - 626) / 2);
		SetDialogPos(cx, cy, 804, 626);
	}

	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_TITLES);
	if (pList)
	{
		pList->SetBorder(false);
		pList->SetBKColorUse(false);
		pList->SetShowHeader(false);
		pList->SetColumn(0, 82, TEXT("Status"));
		pList->SetColumn(1, 180, TEXT("Title"));
		pList->SetColumn(2, 68, TEXT("Req Pts"));
		pList->SetColumn(3, 348, TEXT("Bonus Stats"));
		pList->Refresh();
	}

	RefreshList();
	Show(true);
}

void CNCollectionTitleDlg::SelectTitleTab(SI16 siTitleType)
{
	m_siTitleTab = siTitleType;
	RefreshList();
}

void CNCollectionTitleDlg::RefreshList()
{
	cltCollectionManager* pclMgr = pclClient ? pclClient->pclCollectionManager : NULL;
	cltCharCommon* pclCh = pclClient ? pclClient->pclCM->CR[1] : NULL;
	if (!pclMgr || !pclCh) return;

	CStatic* pHead = m_InterfaceFactory.GetStatic(CTRL_STATIC_TITLE);
	if (pHead)
	{
		SI32 curPts = (m_siTitleTab == COLLECTION_TITLE_ALL)
			? pclCh->clCollectionInfo.GetTotalPoint(pclMgr)
			: pclCh->clCollectionInfo.GetCategoryPoint(pclMgr, m_siTitleTab);
		TCHAR szHead[96];
		StringCchPrintf(szHead, 96, TEXT("%s (%d pts)"), cltCollectionManager::GetCategoryName(m_siTitleTab), curPts);
		pHead->SetText(szHead);
	}

	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_TITLES);
	if (!pList) return;
	pList->Clear();

	stListBoxItemData row;
	for (SI32 i = 0; i < pclMgr->GetTitleCount(); ++i)
	{
		const cltCollectionTitle* pT = pclMgr->GetTitleByArrayIndex(i);
		if (!pT || pT->siTitleType != m_siTitleTab) continue;

		row.Init();
		bool bEquipped = (pclCh->clCollectionInfo.siEquipTitleType == pT->siTitleType &&
						  pclCh->clCollectionInfo.siEquipTitleIndex == pT->siTitleIndex);
		bool bUnlocked = pclMgr->IsTitleUnlocked(&pclCh->clCollectionInfo, pT->siTitleType, pT->siTitleIndex);

		const TCHAR* pszStatus = bEquipped ? TEXT("[Equipped]") : (bUnlocked ? TEXT("[Unlocked]") : TEXT("[Locked]"));
		COLORREF color = bEquipped ? RGB(40, 150, 40) : (bUnlocked ? RGB(30, 100, 210) : RGB(110, 110, 110));

		const TCHAR* pszName = GetTxtFromMgr(pT->siTitleTextNum);
		TCHAR szPts[24], szStats[128];
		StringCchPrintf(szPts, 24, TEXT("%d"), pT->siAchievePoint);
		FormatTitleStats(pT, szStats, 128);

		row.Set(0, (TCHAR*)pszStatus, (SI32)pT->siTitleIndex);
		row.ColumnColor[0] = color;
		row.Set(1, (TCHAR*)(pszName ? pszName : TEXT("Title")), (SI32)pT->siTitleType);
		row.Set(2, szPts);
		row.Set(3, szStats);
		pList->AddItem(&row);
	}
	pList->Refresh();
}

void CALLBACK CNCollectionTitleDlg::StaticCollectionTitleDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl)
{
	((CNCollectionTitleDlg*)pControllerMgr)->CollectionTitleDlgProc(nEvent, nControlID, pControl);
}

void CALLBACK CNCollectionTitleDlg::CollectionTitleDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl)
{
	cltClient* pclclient = (cltClient*)pclClient;
	switch (nControlID)
	{
	case COMMON_DIALOG_CLOSEBUTTON:
	case CTRL_BUTTON_CLOSE:
		DeleteDialog();
		break;
	case CTRL_BUTTON_NAMING:
		if (EVENT_BUTTON_CLICKED == nEvent)
		{
			if (pclclient->m_pDialog[NSELECTNAMING_DLG] == NULL)
				pclclient->CreateInterface(NSELECTNAMING_DLG);
		}
		break;
	case CTRL_BUTTON_TITLE:
		if (EVENT_BUTTON_CLICKED == nEvent) RefreshList();
		break;
	case CTRL_BUTTON_TAB_ALL:
		if (EVENT_BUTTON_CLICKED == nEvent) SelectTitleTab(COLLECTION_TITLE_ALL);
		break;
	case CTRL_BUTTON_CHANGE:
		if (EVENT_BUTTON_CLICKED == nEvent)
		{
			CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_TITLES);
			SI16 sel = pList ? pList->GetSelectedIndex() : -1;
			if (sel >= 0)
			{
				SI16 tidx = (SI16)pList->GetParam(sel, 0);
				SI16 ttype = (SI16)pList->GetParam(sel, 1);
				cltGameMsgRequest_CollectionSetTitle req(ttype, tidx);
				cltMsg clMsg(GAMEMSG_REQUEST_COLLECTION_SETTITLE, sizeof(req), (BYTE*)&req);
				pclClient->SendMsgToServer((sPacketHeader*)&clMsg);
			}
		}
		break;
	case CTRL_BUTTON_NOTUSE:
		if (EVENT_BUTTON_CLICKED == nEvent)
		{
			cltGameMsgRequest_CollectionSetTitle req(-1, -1);
			cltMsg clMsg(GAMEMSG_REQUEST_COLLECTION_SETTITLE, sizeof(req), (BYTE*)&req);
			pclClient->SendMsgToServer((sPacketHeader*)&clMsg);
		}
		break;
	default:
		if (EVENT_BUTTON_CLICKED == nEvent && nControlID >= CTRL_BUTTON_TAB0 && nControlID <= CTRL_BUTTON_TAB7)
		{
			SelectTitleTab((SI16)(nControlID - CTRL_BUTTON_TAB0));
		}
		break;
	}
}

CNCollectionNoticeDlg::CNCollectionNoticeDlg()
{
	m_dwShowTick = 0;
	Initialize();
}

CNCollectionNoticeDlg::~CNCollectionNoticeDlg()
{
	Destroy();
}

void CNCollectionNoticeDlg::Destroy()
{
}

void CNCollectionNoticeDlg::Create()
{
	if (IsCreate()) return;

	CInterfaceFile file;
	if (!file.LoadFile(TEXT("NInterface/Data/NCollection/DLG_NCollectionNotice.ddf"))) return;
	file.CreatePopupDialog(this, NCOLLECTION_NOTICE_DLG, TEXT("dialog_collectionnotice"), NULL);

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_TITLE, this), CTRL_STATIC_TITLE, TEXT("statictext_title"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_EXPLAIN, this), CTRL_STATIC_EXPLAIN, TEXT("statictext_explain"));

	SetActionTimer(500);
	SetTimerOnOff(true);
	Show(false);
}

void CNCollectionNoticeDlg::ShowNotice(const TCHAR* pszTitle, const TCHAR* pszExplain)
{
	CStatic* pT = m_InterfaceFactory.GetStatic(CTRL_STATIC_TITLE);
	CStatic* pE = m_InterfaceFactory.GetStatic(CTRL_STATIC_EXPLAIN);
	if (pT && pszTitle) pT->SetText((TCHAR*)pszTitle);
	if (pE && pszExplain) pE->SetText((TCHAR*)pszExplain);
	m_dwShowTick = GetTickCount();
	Show(true);
}

void CNCollectionNoticeDlg::Action()
{
	if (IsShow() && m_dwShowTick > 0 && (GetTickCount() - m_dwShowTick) >= 4000)
	{
		m_dwShowTick = 0;
		Show(false);
	}
}
