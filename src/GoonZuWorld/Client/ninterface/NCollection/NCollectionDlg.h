#pragma once

#include "../../Client/client.h"
#include "../../InterfaceMgr/DialogController.h"
#include "../../CommonLogic/Collection/CollectionManager.h"

class CCharacterDrawing;
class CNCollectionSubDlg;

class CNCollectionDlg : public CDialogController
{
public:
	enum
	{
		CTRL_STATIC_TOTALPOINT = 100,
		CTRL_STATIC_TITLE0,
		CTRL_STATIC_TITLE1,
		CTRL_STATIC_TITLE2,
		CTRL_STATIC_EXPLAIN0,
		CTRL_STATIC_EXPLAIN1,
		CTRL_STATIC_EXPLAIN2,
		CTRL_STATIC_FLAG0,
		CTRL_STATIC_FLAG1,
		CTRL_STATIC_FLAG2,
		CTRL_BUTTON_CLOSE,
		CTRL_BUTTON_TITLELIST,
		CTRL_BUTTON_TAB_OVERVIEW,
		CTRL_BUTTON_TAB0,
		CTRL_BUTTON_TAB1,
		CTRL_BUTTON_TAB2,
		CTRL_BUTTON_TAB3,
		CTRL_BUTTON_TAB4,
		CTRL_BUTTON_TAB5,
		CTRL_BUTTON_TAB6,
		CTRL_BUTTON_TAB7,
		CTRL_LIST_STATE,
	};

	CNCollectionDlg();
	~CNCollectionDlg();

	void Create();
	void Destroy();
	void RefreshAll();
	void SelectCategory(SI16 siType);
	void ShowOverviewControls(bool bShow);

	static void CALLBACK StaticCollectionDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl);
	void CALLBACK CollectionDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl);

	InterfaceFactory m_InterfaceFactory;
	CNCollectionSubDlg* m_pSubDlg;
	SI16 m_siCurrentTab;
};

class CNCollectionSubDlg : public CDialogController
{
public:
	enum
	{
		CTRL_STATIC_NAME = 200,
		CTRL_BUTTON_APPLY,
		CTRL_BUTTON_TITLELIST,
		CTRL_LIST_ITEMS,
	};

	CNCollectionSubDlg();
	~CNCollectionSubDlg();

	void Create();
	void Create(CControllerMgr* pParent);
	void Destroy();
	void SetCategory(SI16 siType);
	void RefreshList();
	void SelectPreviewEntry(SI16 colType, SI16 colIndex);
	void DrawDialogLast(SI32 ScreenRX, SI32 ScreenRY);

	static void CALLBACK StaticCollectionSubDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl);
	void CALLBACK CollectionSubDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl);

	InterfaceFactory m_InterfaceFactory;
	SI16 m_siCategoryType;
	SI16 m_siSelectedIndex;
	const cltCollectionEntry* m_pSelectedEntry;
	CCharacterDrawing* m_pCharDraw;
	TSpr m_sprPreview;
	TCHAR m_szLoadedSpr[128];
	cltAniInfo m_clAniInfo;
	SI32 m_siPreviewAniType;
	SI32 m_siSprFrame;
	DWORD m_dwLastSprTick;
};

class CNCollectionTitleDlg : public CDialogController
{
public:
	enum
	{
		CTRL_STATIC_TITLE = 300,
		CTRL_BUTTON_CLOSE,
		CTRL_BUTTON_NAMING,
		CTRL_BUTTON_TITLE,
		CTRL_BUTTON_CHANGE,
		CTRL_BUTTON_NOTUSE,
		CTRL_BUTTON_TAB_ALL,
		CTRL_BUTTON_TAB0,
		CTRL_BUTTON_TAB1,
		CTRL_BUTTON_TAB2,
		CTRL_BUTTON_TAB3,
		CTRL_BUTTON_TAB4,
		CTRL_BUTTON_TAB5,
		CTRL_BUTTON_TAB6,
		CTRL_BUTTON_TAB7,
		CTRL_LIST_TITLES,
	};

	CNCollectionTitleDlg();
	~CNCollectionTitleDlg();

	void Create();
	void Destroy();
	void SelectTitleTab(SI16 siTitleType);
	void RefreshList();

	static void CALLBACK StaticCollectionTitleDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl);
	void CALLBACK CollectionTitleDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl);

	InterfaceFactory m_InterfaceFactory;
	SI16 m_siTitleTab;
};

class CNCollectionNoticeDlg : public CDialogController
{
public:
	enum
	{
		CTRL_STATIC_TITLE = 400,
		CTRL_STATIC_EXPLAIN,
	};

	CNCollectionNoticeDlg();
	~CNCollectionNoticeDlg();

	void Create();
	void Destroy();
	void Action();
	void DrawDialogLast(SI32 ScreenRX, SI32 ScreenRY);
	void ShowNotice(const TCHAR* pszTitle, const TCHAR* pszExplain, SI32 siItemUnique = 0, SI16 siColType = -1, SI16 siColIndex = -1);

	static void CALLBACK StaticCollectionNoticeDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl);

	InterfaceFactory m_InterfaceFactory;
	DWORD m_dwShowTick;
	SI32 m_siItemUnique;
	SI16 m_siColType;
	SI16 m_siColIndex;
	TSpr m_sprFlag;
};
