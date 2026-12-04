

//---------------------------------
// 2004/9/18 ¼ºÁØ¿±
//---------------------------------

#include "CommonLogic.h"
#include "Client.h"
#include "Resource.h"


//#include "../../lib/WebHTML/WebHTML.h"
#include "../../InterfaceMgr/Interface/ComboBox.h"
#include "../../InterfaceMgr/interface/Static.h"
#include "../../InterfaceMgr/interface/Button.h"
#include "../../InterfaceMgr/interface/List.h"

#include "../../InterfaceMgr/InterfaceMgr.h"
#include "../../InterfaceMgr/InterfaceImgMgr/InterfaceImgMgr.h"

#include "../../InterfaceMgr/InterfaceFile.h"
extern cltCommonLogic* pclClient;

NHintDlgExplain::NHintDlgExplain()
{
	//m_hDlg	= NULL;
	m_DlgRectInitSwitch = FALSE;	
	//m_hHitBitmap = NULL;
	//m_hInst = NULL ;
	//m_hWnd = NULL ;

	m_pNHintStatic1 = NULL; 
	m_pNHintStatic2 = NULL;
	m_pNHintCombo = NULL;
	m_pNHintList = NULL;
	m_pNHintButton = NULL;
}

NHintDlgExplain::~NHintDlgExplain()
{
	SAFE_DELETE(m_pNHintStatic1);
	SAFE_DELETE(m_pNHintStatic2);
	SAFE_DELETE(m_pNHintCombo);
	SAFE_DELETE(m_pNHintList);
	SAFE_DELETE(m_pNHintButton);

}

void NHintDlgExplain::Create()
{
	//m_hDlg = CreateDialog(hinst, MAKEINTRESOURCE(IDD_DIALOG_HINT), hwnd, HintDlgExplainStaticProc);

	ReadListFile();
	if(!IsCreate())
	{
		CInterfaceFile file;

		file.LoadFile("NInterface/Data/NHint/DLG_NHint.ddf");
		file.CreatePopupDialog( this, NHINT_DLG, "dialog_NHint", NHintDlgExplainStaticProc);		

	
		m_pNHintStatic1 = new CStatic(this); 
		m_pNHintStatic2 = new CStatic(this);
		m_pNHintCombo = new CComboBox(this);
		m_pNHintList = new CList(this);
		m_pNHintButton = new CButton(this);
	
		file.CreateControl(m_pNHintStatic1, NHINT_STATIC1, "statictext_NHint1");
		file.CreateControl(m_pNHintStatic2, NHINT_STATIC2, "statictext_NHint2");
		file.CreateControl(m_pNHintCombo, NHINT_EDIT, "combobox_NHint");
		file.CreateControl(m_pNHintList,NHINT_LIST, "listbox_NHint");
		file.CreateControl(m_pNHintButton, NHINT_BUTTON, "button_NHint");
	}

	//ShowWindow(m_hDlg, SW_HIDE);
}

void NHintDlgExplain::Show(char * szFileName)
{
}

void CALLBACK NHintDlgExplain::NHintDlgExplainStaticProc(CControllerMgr *pControllerMgr, UINT nEvent, int nControlID, CControllerObj *pControl)
{	
	NHintDlgExplain *pThis = (NHintDlgExplain*) pControllerMgr;
	pThis->NHintDlgExplainProc( nEvent, nControlID, pControl );
}

void CALLBACK NHintDlgExplain::NHintDlgExplainProc(UINT nEvent, int nControlID, CControllerObj* pControl)
{
	return  ;
}

SI32 NHintDlgExplain::GetExplainType(char* pExplainType)
{
	return -1 ;
	
}

void NHintDlgExplain::ShowExplainHint(HWND hDlg, SI32 siHintType)
{
}

void NHintDlgExplain::Set(char * szFileName )
{
}

void NHintDlgExplain::ReadListFile()
{
}

void NHintDlgExplain::ShowList(char * szFileName)
{
}


