#pragma once

#include "../../Client/client.h"
#include "../../InterfaceMgr/DialogController.h"
#include "../../CommonLogic/Collection/CollectionManager.h"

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

	static void CALLBACK StaticCollectionDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl);
	void CALLBACK CollectionDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl);

	InterfaceFactory m_InterfaceFactory;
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
	void Destroy();
	void SetCategory(SI16 siType);
	void RefreshList();

	static void CALLBACK StaticCollectionSubDlgProc(CControllerMgr* pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl);
	void CALLBACK CollectionSubDlgProc(UINT nEvent, int nControlID, CControllerObj* pControl);

	InterfaceFactory m_InterfaceFactory;
	SI16 m_siCategoryType;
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
	void ShowNotice(const TCHAR* pszTitle, const TCHAR* pszExplain);

	InterfaceFactory m_InterfaceFactory;
	DWORD m_dwShowTick;
};
