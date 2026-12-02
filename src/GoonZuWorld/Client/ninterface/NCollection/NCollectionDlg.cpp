#include "NCollectionDlg.h"
#include "../../InterfaceMgr/InterfaceFile.h"
#include "../../CommonLogic/CommonLogic.h"
#include "../../CommonLogic/Msg/MsgType-Collection.h"
#include "Char/CharManager/CharManager.h"
#include "../../common/Char/CCD/CharacterDrawing.h"

extern cltCommonLogic* pclClient;

// Tab button visual order (left-to-right in DLG_NCollection.ddf & DLG_NCollectionTitle.ddf):
// Cushion, Clothes, Hat, Cloak (Mantle), Mount (Horse), Spirit (Transform), Summon, Guardian (SoulGuard)
static const SI16 s_TabToCategory[8] =
{
	COLLECTION_TYPE_CUSHION,
	COLLECTION_TYPE_CLOTHES,
	COLLECTION_TYPE_HAT,
	COLLECTION_TYPE_MANTLE,
	COLLECTION_TYPE_HORSE,
	COLLECTION_TYPE_TRANSFORM,
	COLLECTION_TYPE_SUMMON,
	COLLECTION_TYPE_SOULGUARD,
};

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
	m_pSubDlg = NULL;
	m_siCurrentTab = -1;
	Initialize();
}

CNCollectionDlg::~CNCollectionDlg()
{
	Destroy();
}

void CNCollectionDlg::Destroy()
{
	if (m_pSubDlg)
	{
		delete m_pSubDlg;
		m_pSubDlg = NULL;
	}
}

void CNCollectionDlg::ShowOverviewControls(bool bShow)
{
	for (SI32 i = 0; i < 3; ++i)
	{
		CStatic* pT = m_InterfaceFactory.GetStatic(CTRL_STATIC_TITLE0 + i);
		CStatic* pE = m_InterfaceFactory.GetStatic(CTRL_STATIC_EXPLAIN0 + i);
		CStatic* pF = m_InterfaceFactory.GetStatic(CTRL_STATIC_FLAG0 + i);
		if (pT) pT->Show(bShow);
		if (pE) pE->Show(bShow);
		if (pF) pF->Show(bShow);
	}
	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_STATE);
	if (pList) pList->Show(bShow);
	CButton* pTitleBtn = m_InterfaceFactory.GetButton(CTRL_BUTTON_TITLELIST);
	if (pTitleBtn) pTitleBtn->Show(bShow);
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
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB0, this), CTRL_BUTTON_TAB0, TEXT("button_tab09"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB1, this), CTRL_BUTTON_TAB1, TEXT("button_tab00"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB2, this), CTRL_BUTTON_TAB2, TEXT("button_tab01"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB3, this), CTRL_BUTTON_TAB3, TEXT("button_tab02"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB4, this), CTRL_BUTTON_TAB4, TEXT("button_tab03"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB5, this), CTRL_BUTTON_TAB5, TEXT("button_tab05"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB6, this), CTRL_BUTTON_TAB6, TEXT("button_tab06"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB7, this), CTRL_BUTTON_TAB7, TEXT("button_tab07"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TAB_OVERVIEW, this), CTRL_BUTTON_TAB_OVERVIEW, TEXT("button_tab08"));

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(LIST, CTRL_LIST_STATE, this), CTRL_LIST_STATE, TEXT("listbox_collecte_state"));

	CStatic* pTotal = m_InterfaceFactory.GetStatic(CTRL_STATIC_TOTALPOINT);
	if (pTotal)
	{
		pTotal->MoveControl(210, 70);
		pTotal->SetTextPrintOption(DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	}

	cltClient* pclclient = (cltClient*)pclClient;
	if (pclclient)
	{
		SI16 cx = (SI16)(MAP_TILE_XSIZE + max(0, (pclclient->GetScreenXSize() - 804) / 2));
		SI16 cy = (SI16)(MAP_TILE_YSIZE + max(0, (pclclient->GetScreenYSize() - 626) / 2));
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

	m_pSubDlg = new CNCollectionSubDlg();
	m_pSubDlg->Create(this);
	m_pSubDlg->Show(false);

	cltGameMsgRequest_CollectionInfo req;
	cltMsg clMsg(GAMEMSG_REQUEST_COLLECTION_INFO, sizeof(req), (BYTE*)&req);
	pclClient->SendMsgToServer((sPacketHeader*)&clMsg);

	RefreshAll();
	Show(true);
}

void CNCollectionDlg::SelectCategory(SI16 siType)
{
	m_siCurrentTab = siType;
	if (siType < 0)
	{
		if (m_pSubDlg)
			m_pSubDlg->Show(false);
		ShowOverviewControls(true);
		RefreshAll();
		return;
	}

	ShowOverviewControls(false);
	if (m_pSubDlg)
	{
		m_pSubDlg->SetCategory(siType);
		m_pSubDlg->Show(true);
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

	if (m_pSubDlg && m_pSubDlg->IsShow())
		m_pSubDlg->RefreshList();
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
			SelectCategory(s_TabToCategory[nControlID - CTRL_BUTTON_TAB0]);
		}
		break;
	}
}

CNCollectionSubDlg::CNCollectionSubDlg()
{
	m_siCategoryType = COLLECTION_TYPE_CUSHION;
	m_siSelectedIndex = -1;
	m_pSelectedEntry = NULL;
	m_pCharDraw = NULL;
	ZeroMemory(&m_sprPreview, sizeof(m_sprPreview));
	m_szLoadedSpr[0] = 0;
	m_clAniInfo.Init1();
	m_siPreviewAniType = WT2U;
	m_siSprFrame = 0;
	m_dwLastSprTick = 0;
	Initialize();
}

CNCollectionSubDlg::~CNCollectionSubDlg()
{
	Destroy();
}

void CNCollectionSubDlg::Destroy()
{
	if (m_sprPreview.pImage)
	{
		GP.FreeSpr(m_sprPreview);
		ZeroMemory(&m_sprPreview, sizeof(m_sprPreview));
	}
	m_szLoadedSpr[0] = 0;
	SAFE_DELETE(m_pCharDraw);
}

void CNCollectionSubDlg::Create()
{
	Create(NULL);
}

void CNCollectionSubDlg::Create(CControllerMgr* pParent)
{
	if (IsCreate()) return;

	CInterfaceFile file;
	if (!file.LoadFile(TEXT("NInterface/Data/NCollection/DLG_NCollectionSub.ddf"))) return;
	if (pParent)
		file.CreateChildDialog(this, NCOLLECTION_SUB_DLG, TEXT("dialog_collection_sub"), StaticCollectionSubDlgProc, pParent);
	else
		file.CreatePopupDialog(this, NCOLLECTION_SUB_DLG, TEXT("dialog_collection_sub"), StaticCollectionSubDlgProc);

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_NAME, this), CTRL_STATIC_NAME, TEXT("statictext_name"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_APPLY, this), CTRL_BUTTON_APPLY, TEXT("button_apply"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(BUTTON, CTRL_BUTTON_TITLELIST, this), CTRL_BUTTON_TITLELIST, TEXT("button_titlelist"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(LIST, CTRL_LIST_ITEMS, this), CTRL_LIST_ITEMS, TEXT("listbox_itemlist"));

	CStatic* pName = m_InterfaceFactory.GetStatic(CTRL_STATIC_NAME);
	if (pName)
		pName->SetTextPrintOption(DT_CENTER | DT_VCENTER | DT_SINGLELINE);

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
}

void CNCollectionSubDlg::SetCategory(SI16 siType)
{
	if (m_siCategoryType != siType)
	{
		m_siSelectedIndex = -1;
		m_pSelectedEntry = NULL;
	}
	m_siCategoryType = siType;
	RefreshList();
}

void CNCollectionSubDlg::SelectPreviewEntry(SI16 colType, SI16 colIndex)
{
	cltCollectionManager* pclMgr = pclClient ? pclClient->pclCollectionManager : NULL;
	cltCharCommon* pclCh = pclClient ? pclClient->pclCM->CR[1] : NULL;
	if (!pclMgr || !pclCh) return;

	m_siSelectedIndex = colIndex;
	m_pSelectedEntry = pclMgr->GetEntry(colType, colIndex);
	m_siSprFrame = 0;
	m_dwLastSprTick = GetTickCount();
	m_clAniInfo.Init1();

	CStatic* pName = m_InterfaceFactory.GetStatic(CTRL_STATIC_NAME);
	if (pName)
	{
		const TCHAR* pszItemName = (m_pSelectedEntry && pclClient->pclItemManager && m_pSelectedEntry->siItemUnique > 0)
			? pclClient->pclItemManager->GetName(m_pSelectedEntry->siItemUnique)
			: NULL;
		TCHAR szTitle[160];
		if (pszItemName && pszItemName[0] != 0)
		{
			StringCchPrintf(szTitle, 160, TEXT("%s  |  %s (%d / %d)"),
				pszItemName,
				cltCollectionManager::GetCategoryName(m_siCategoryType),
				pclCh->clCollectionInfo.GetCategoryCount(pclMgr, m_siCategoryType),
				pclMgr->GetCategoryTotalCount(m_siCategoryType));
		}
		else
		{
			StringCchPrintf(szTitle, 160, TEXT("%s (%d / %d)"),
				cltCollectionManager::GetCategoryName(m_siCategoryType),
				pclCh->clCollectionInfo.GetCategoryCount(pclMgr, m_siCategoryType),
				pclMgr->GetCategoryTotalCount(m_siCategoryType));
		}
		pName->SetText(szTitle);
	}

	if (!m_pSelectedEntry) return;

	if (m_pSelectedEntry->siAniMode == COLLECTION_ANI_MODE_SPR && m_pSelectedEntry->szSprFile[0] != 0)
	{
		if (_tcsicmp(m_szLoadedSpr, m_pSelectedEntry->szSprFile) != 0)
		{
			if (m_sprPreview.pImage)
			{
				GP.FreeSpr(m_sprPreview);
				ZeroMemory(&m_sprPreview, sizeof(m_sprPreview));
			}
			StringCchCopy(m_szLoadedSpr, 128, m_pSelectedEntry->szSprFile);
			GP.LoadSprFromFile(m_szLoadedSpr, &m_sprPreview);
		}
	}
	else if (m_pSelectedEntry->siAniMode == COLLECTION_ANI_MODE_EQUIP && pclClient->pclItemManager)
	{
		if (!m_pCharDraw)
			m_pCharDraw = new CCharacterDrawing(pclClient->GameMode);

		if (m_pCharDraw)
		{
			char szHelmet[32] = "KOR01";
			char szArmour[32] = "KOR01";
			char szWeapon[32] = "KOR01";
			char szMantle[32] = "";

			SI32 ref = pclClient->pclItemManager->FindItemRefFromUnique(m_pSelectedEntry->siItemUnique);
			const char* armcode = (ref > 0 && pclClient->pclItemManager->pclItemInfo[ref])
				? pclClient->pclItemManager->pclItemInfo[ref]->GetArmCode()
				: NULL;
			if (armcode && armcode[0] != 0)
			{
				if (m_pSelectedEntry->siType == COLLECTION_TYPE_HAT)
					StringCchCopyA(szHelmet, 32, armcode);
				else if (m_pSelectedEntry->siType == COLLECTION_TYPE_CLOTHES)
					StringCchCopyA(szArmour, 32, armcode);
				else if (m_pSelectedEntry->siType == COLLECTION_TYPE_MANTLE)
					StringCchCopyA(szMantle, 32, armcode);
			}

			SI32 tempKind = pclCh->GetKind();
			if (tempKind <= 0 || tempKind >= MAX_KIND_NUMBER ||
				tempKind == pclClient->GetUniqueFromHash(TEXT("KIND_GOONZUMASTER")))
			{
				tempKind = KIND_HERO1;
			}

			m_pCharDraw->LoadItemCodeData((SI16)tempKind, szHelmet, szArmour, szWeapon, szMantle, "", 0, NULL);
			m_siPreviewAniType = WT2U;
			SI32 delay = m_pCharDraw->GetDelayTime(m_siPreviewAniType, tempKind);
			SI32 instant = m_pCharDraw->GetFrameNum(m_siPreviewAniType) - 1;
			m_clAniInfo.SetAniDelay(delay > 0 ? delay : 3);
			m_clAniInfo.SetAniInstant(instant >= 0 ? instant : 0);
		}
	}
	else if (m_pSelectedEntry->siAniMode == COLLECTION_ANI_MODE_KIND)
	{
		m_clAniInfo.SetAniDelay(3);
	}
}

void CNCollectionSubDlg::DrawDialogLast(SI32 ScreenRX, SI32 ScreenRY)
{
	if (!IsShow() || !m_pSelectedEntry || !pclClient) return;

	SI32 stageX = ScreenRX + GetX() + 526;
	SI32 stageY = ScreenRY + GetY() + 225;
	bool bDrawn = false;

	if (m_pSelectedEntry->siAniMode == COLLECTION_ANI_MODE_SPR &&
		m_sprPreview.pImage != NULL && m_sprPreview.GetImageNum() > 0)
	{
		DWORD now = GetTickCount();
		DWORD delayMs = (m_pSelectedEntry->siAniDelay > 0) ? (DWORD)m_pSelectedEntry->siAniDelay : 100;
		if (now - m_dwLastSprTick >= delayMs)
		{
			m_dwLastSprTick = now;
			m_siSprFrame = (m_siSprFrame + 1) % m_sprPreview.GetImageNum();
		}
		SI32 drawX = stageX - (m_sprPreview.GetXSize() / 2) + m_pSelectedEntry->siAdjustX;
		SI32 drawY = stageY - (m_sprPreview.GetYSize() / 2) + m_pSelectedEntry->siAdjustY;
		GP.PutSpr(&m_sprPreview, drawX, drawY, m_siSprFrame);
		bDrawn = true;
	}
	else if (m_pSelectedEntry->siAniMode == COLLECTION_ANI_MODE_EQUIP && m_pCharDraw)
	{
		SI32 framenumber = m_pCharDraw->GetFrameNum(m_siPreviewAniType);
		SI32 delay = (((cltClient*)pclClient)->GetFrameDelay() == 25)
			? (m_clAniInfo.siAniDelay * 2)
			: m_clAniInfo.siAniDelay;
		if (delay <= 0) delay = 3;

		m_clAniInfo.IncreaseAniDelayor(1);
		if (m_clAniInfo.GetAniDelayor() >= delay)
		{
			m_clAniInfo.SetAniDelayor(0);
			m_clAniInfo.IncreaseAniStep(1);
			if (framenumber <= 0)
				m_clAniInfo.SetAniStep(0);
			else
				m_clAniInfo.SetAniStep(m_clAniInfo.GetAniStep() % framenumber);
		}

		m_pCharDraw->DrawCharacterSelectMode(
			(short)m_siPreviewAniType,
			(char)CCD_SOUTH_EAST,
			(short)m_clAniInfo.GetAniStep(),
			(short)(stageX - (CHARACTER_TILE_WIDTH / 2) + m_pSelectedEntry->siAdjustX),
			(short)(stageY - (CHARACTER_TILE_HEIGHT / 2) + m_pSelectedEntry->siAdjustY));
		bDrawn = true;
	}
	else if (m_pSelectedEntry->siAniMode == COLLECTION_ANI_MODE_KIND &&
		m_pSelectedEntry->siKind > 0 && m_pSelectedEntry->siKind < MAX_KIND_NUMBER &&
		pclClient->pclKindInfoSet)
	{
		cltKindInfo* pclKI = pclClient->pclKindInfoSet->pclKI[m_pSelectedEntry->siKind];
		if (!pclKI && pclClient->IsCountrySwitch(Switch_Summon_Separate))
			pclKI = pclClient->pclKindInfoSet->pclSummonKI[m_pSelectedEntry->siKind];

		if (pclKI)
		{
			SI32 aniType = ANITYPE_WAIT0;
			SI32 aniref = pclKI->clCharAniManager.FindRefFromAnitype(aniType);
			if (aniref < 0)
			{
				aniType = ANITYPE_WAIT1;
				aniref = pclKI->clCharAniManager.FindRefFromAnitype(aniType);
			}
			if (aniref >= 0)
			{
				SI32 framenumber = pclKI->clCharAniManager.GetFrameNum(aniref);
				SI32 delay = (((cltClient*)pclClient)->GetFrameDelay() == 25)
					? (m_clAniInfo.siAniDelay * 2)
					: m_clAniInfo.siAniDelay;
				if (delay <= 0) delay = 3;

				m_clAniInfo.IncreaseAniDelayor(1);
				if (m_clAniInfo.GetAniDelayor() >= delay)
				{
					m_clAniInfo.SetAniDelayor(0);
					m_clAniInfo.IncreaseAniStep(1);
					if (framenumber <= 0)
						m_clAniInfo.SetAniStep(0);
					else
						m_clAniInfo.SetAniStep(m_clAniInfo.GetAniStep() % framenumber);
				}

				TSpr* pSpr = NULL;
				SI32 siFont = 0;
				bool bReverse = false;
				SI32 siEffect = 0;
				pclKI->clCharAniManager.DecideDrawImg(aniType, SOUTH | EAST, m_clAniInfo, TABS(pclClient->CurrentClock), &pSpr, &siFont, &bReverse, &siEffect);
				if (pSpr)
				{
					SI32 drawX = stageX - (pSpr->GetXSize() / 2) + m_pSelectedEntry->siAdjustX;
					SI32 drawY = stageY - (pSpr->GetYSize() / 2) + m_pSelectedEntry->siAdjustY;
					GP.PutSpr(pSpr, drawX, drawY, siFont, bReverse);
					bDrawn = true;
				}
			}
		}
	}

	if (!bDrawn && m_pSelectedEntry->siItemUnique > 0 && pclClient->pclItemManager)
	{
		SI32 gImgIdx = -1, gFont = -1;
		if (pclClient->pclItemManager->GetItemGImageFileIndexAndFont(m_pSelectedEntry->siItemUnique, &gImgIdx, &gFont))
		{
			TSpr* pItemSpr = pclClient->GetGlobalSpr(gImgIdx);
			if (pItemSpr)
			{
				GP.PutSpr(pItemSpr, stageX - pItemSpr->GetXSize() / 2, stageY - pItemSpr->GetYSize() / 2, gFont);
			}
		}
	}
}

void CNCollectionSubDlg::RefreshList()
{
	cltCollectionManager* pclMgr = pclClient ? pclClient->pclCollectionManager : NULL;
	cltCharCommon* pclCh = pclClient ? pclClient->pclCM->CR[1] : NULL;
	if (!pclMgr || !pclCh) return;

	CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_ITEMS);
	if (!pList) return;
	pList->Clear();

	stListBoxItemData row;
	SI32 total = pclMgr->GetEntryCount();
	SI16 rowIdx = 0;
	SI16 selRow = -1;
	SI16 firstColIdx = -1;
	SI16 selColIdx = -1;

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

		if (firstColIdx < 0)
			firstColIdx = pEntry->siIndex;
		if (pEntry->siIndex == m_siSelectedIndex)
		{
			selRow = rowIdx;
			selColIdx = pEntry->siIndex;
		}
		++rowIdx;
	}

	if (rowIdx > 0 && selRow < 0)
	{
		selRow = 0;
		selColIdx = firstColIdx;
	}
	if (selRow >= 0)
		pList->SetSelectIndex(selRow);
	pList->Refresh();

	if (selColIdx >= 0)
		SelectPreviewEntry(m_siCategoryType, selColIdx);
	else
	{
		m_pSelectedEntry = NULL;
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
	}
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
		if (EVENT_LISTBOX_SELECTION == nEvent)
		{
			CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_ITEMS);
			SI16 sel = pList ? pList->GetSelectedIndex() : -1;
			if (sel >= 0)
			{
				SI16 colIndex = (SI16)pList->GetParam(sel, 0);
				SI16 colType = (SI16)pList->GetParam(sel, 1);
				SelectPreviewEntry(colType, colIndex);
			}
		}
		else if (EVENT_LISTBOX_ITEM_DBLCLK == nEvent)
		{
			CList* pList = m_InterfaceFactory.GetList(CTRL_LIST_ITEMS);
			SI16 sel = pList ? pList->GetSelectedIndex() : -1;
			if (sel >= 0)
			{
				SI16 colIndex = (SI16)pList->GetParam(sel, 0);
				SI16 colType = (SI16)pList->GetParam(sel, 1);
				SelectPreviewEntry(colType, colIndex);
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
		SI16 cx = (SI16)(MAP_TILE_XSIZE + max(0, (pclclient->GetScreenXSize() - 804) / 2));
		SI16 cy = (SI16)(MAP_TILE_YSIZE + max(0, (pclclient->GetScreenYSize() - 626) / 2));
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
			SelectTitleTab(s_TabToCategory[nControlID - CTRL_BUTTON_TAB0]);
		}
		break;
	}
}

void CALLBACK CNCollectionNoticeDlg::StaticCollectionNoticeDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl)
{
	CNCollectionNoticeDlg* pThis = (CNCollectionNoticeDlg*)pControllerMgr;
	if (pThis && nControlID == COMMON_DIALOG_CLOSEBUTTON)
	{
		pThis->m_dwShowTick = 0;
		pThis->Show(false);
	}
}

CNCollectionNoticeDlg::CNCollectionNoticeDlg()
{
	m_dwShowTick = 0;
	m_siItemUnique = 0;
	m_siColType = -1;
	m_siColIndex = -1;
	ZeroMemory(&m_sprFlag, sizeof(m_sprFlag));
	Initialize();
}

CNCollectionNoticeDlg::~CNCollectionNoticeDlg()
{
	Destroy();
}

void CNCollectionNoticeDlg::Destroy()
{
	if (m_sprFlag.pImage)
	{
		GP.FreeSpr(m_sprFlag);
		ZeroMemory(&m_sprFlag, sizeof(m_sprFlag));
	}
}

void CNCollectionNoticeDlg::Create()
{
	if (IsCreate()) return;

	CInterfaceFile file;
	if (!file.LoadFile(TEXT("NInterface/Data/NCollection/DLG_NCollectionNotice.ddf"))) return;
	file.CreatePopupDialog(this, NCOLLECTION_NOTICE_DLG, TEXT("dialog_collectionnotice"), StaticCollectionNoticeDlgProc);

	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_TITLE, this), CTRL_STATIC_TITLE, TEXT("statictext_title"));
	file.CreateControl(m_InterfaceFactory.CreateUserInterface(STATIC, CTRL_STATIC_EXPLAIN, this), CTRL_STATIC_EXPLAIN, TEXT("statictext_explain"));

	cltClient* pclclient = (cltClient*)pclClient;
	if (pclclient)
	{
		SI16 cx = (SI16)(MAP_TILE_XSIZE + max(0, (pclclient->GetScreenXSize() - 316) / 2));
		SI16 cy = (SI16)(MAP_TILE_YSIZE + max(0, (pclclient->GetScreenYSize() - 288) / 3));
		SetDialogPos(cx, cy, 316, 288);
	}

	CStatic* pT = m_InterfaceFactory.GetStatic(CTRL_STATIC_TITLE);
	if (pT)
	{
		pT->MoveControl(33, 46);
		pT->SetSurfaceWidth(250);
		pT->SetSurfaceHeight(30);
		pT->SetTextPrintOption(DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		pT->SetFontWeight(FW_BOLD);
		pT->SetFontHeight(15);
		pT->SetFontColor(RGB(70, 30, 0));
	}

	CStatic* pE = m_InterfaceFactory.GetStatic(CTRL_STATIC_EXPLAIN);
	if (pE)
	{
		pE->MoveControl(22, 206);
		pE->SetSurfaceWidth(272);
		pE->SetSurfaceHeight(62);
		pE->SetTextPrintOption(DT_CENTER | DT_VCENTER | DT_WORDBREAK);
		pE->SetFontHeight(13);
		pE->SetFontColor(RGB(45, 32, 18));
	}

	GP.LoadSprFromFile(TEXT("ninterface/image/image_50x50_collection_flag_00.spr"), &m_sprFlag);

	SetActionTimer(500);
	SetTimerOnOff(true);
	Show(false);
}

void CNCollectionNoticeDlg::ShowNotice(const TCHAR* pszTitle, const TCHAR* pszExplain, SI32 siItemUnique, SI16 siColType, SI16 siColIndex)
{
	m_siItemUnique = siItemUnique;
	m_siColType = siColType;
	m_siColIndex = siColIndex;

	cltClient* pclclient = (cltClient*)pclClient;
	if (pclclient)
	{
		SI16 cx = (SI16)(MAP_TILE_XSIZE + max(0, (pclclient->GetScreenXSize() - 316) / 2));
		SI16 cy = (SI16)(MAP_TILE_YSIZE + max(0, (pclclient->GetScreenYSize() - 288) / 3));
		SetDialogPos(cx, cy, 316, 288);
	}

	CStatic* pT = m_InterfaceFactory.GetStatic(CTRL_STATIC_TITLE);
	CStatic* pE = m_InterfaceFactory.GetStatic(CTRL_STATIC_EXPLAIN);
	if (pT && pszTitle) pT->SetText((TCHAR*)pszTitle);
	if (pE && pszExplain) pE->SetText((TCHAR*)pszExplain);
	m_dwShowTick = GetTickCount();
	Show(true);
}

void CNCollectionNoticeDlg::DrawDialogLast(SI32 ScreenRX, SI32 ScreenRY)
{
	if (!IsShow() || !pclClient) return;

	SI32 cx = GetX() + ScreenRX + 158;
	SI32 cy = GetY() + ScreenRY + 144;
	bool bDrawn = false;

	if (m_siItemUnique > 0 && pclClient->pclItemManager)
	{
		SI32 gImgIdx = -1, gFont = -1;
		if (pclClient->pclItemManager->GetItemGImageFileIndexAndFont(m_siItemUnique, &gImgIdx, &gFont))
		{
			TSpr* pItemSpr = pclClient->GetGlobalSpr(gImgIdx);
			if (pItemSpr)
			{
				GP.PutSpr(pItemSpr, cx - pItemSpr->GetXSize() / 2, cy - pItemSpr->GetYSize() / 2, gFont);
				bDrawn = true;
			}
		}
	}

	if (!bDrawn && m_sprFlag.pImage != NULL && m_sprFlag.GetImageNum() > 0)
	{
		SI32 frame = 0;
		if (m_siColType >= 0)
			frame = min((SI32)m_siColType, m_sprFlag.GetImageNum() - 1);
		GP.PutSpr(&m_sprFlag, cx - m_sprFlag.GetXSize() / 2, cy - m_sprFlag.GetYSize() / 2, frame);
	}
}

void CNCollectionNoticeDlg::Action()
{
	if (IsShow() && m_dwShowTick > 0 && (GetTickCount() - m_dwShowTick) >= 4500)
	{
		m_dwShowTick = 0;
		Show(false);
	}
}
