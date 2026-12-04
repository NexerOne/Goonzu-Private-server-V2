#include "TestDlg.h"
#include "TestDlg1.h"
#include "TestDlg2.h"
#include "TestDlg3.h"

#include "../../InterfaceMgr/InterfaceMgr.h"

#include "../../InterfaceMgr/Interface/Edit.h"
#include "../../InterfaceMgr/Interface/ListView.h"
#include "../../InterfaceMgr/Interface/Button.h"
#include "../../InterfaceMgr/Interface/List.h"
#include "../../InterfaceMgr/Interface/RadioButton.h"
#include "../../InterfaceMgr/Interface/CheckBox.h"

#include "../../Client.h"
extern cltCommonLogic* pclClient;

CTestDlg::CTestDlg() : CDialogController()
{
	m_pButton1 = NULL;
	m_pButton2 = NULL;
	m_pButton3 = NULL;

	m_pCheckBox = NULL;
	m_pRadioButton1 = NULL;
	m_pRadioButton2 = NULL;

	m_pDlg1 = NULL;
	m_pDlg2 = NULL;
	//m_pDlg3 = NULL;
}

CTestDlg::~CTestDlg()
{
	if ( m_pButton1 )
	{
		delete m_pButton1;
		m_pButton1 = NULL;
	}

	if ( m_pButton2 )
	{
		delete m_pButton2;
		m_pButton2 = NULL;
	}

	if ( m_pButton3 )
	{
		delete m_pButton3;
		m_pButton3 = NULL;
	}


	if ( m_pDlg1 )
	{
		delete m_pDlg1;
		m_pDlg1 = NULL;
	}

	if ( m_pDlg2 )
	{
		delete m_pDlg2;
		m_pDlg2 = NULL;
	}

	//if ( m_pDlg3 )
//	{
//		delete m_pDlg3;
//		m_pDlg3 = NULL;
//	}


	if ( m_pCheckBox )
	{
		delete m_pCheckBox;
		m_pCheckBox = NULL;
	}

	if ( m_pRadioButton1 )
	{
		delete m_pRadioButton1;
		m_pRadioButton1 = NULL;
	}

	if ( m_pRadioButton2 )
	{
		delete m_pRadioButton2;
		m_pRadioButton2 = NULL;
	}
}


void CTestDlg::Create()
{	
	if ( !IsCreate() )
	{
		CDialogController::Create( TEST_DLG, CONTROLLER_KIND_POPUPDIALOG, NULL, StaticCallBackDialogTest, TEXT("TestDlg"), TEXT("NInterface/Interface/Interface_20X20_00_109.Spr"), 9, true, 9, 300, 100, 500, 500 );

		m_pButton1 = new CButton( this );
		m_pButton1->Create( TEST_DIALOG_BUTTON1, TEXT("1¹ø"), NULL, 0, false, 0, 30, 30, 120, 50, 120, 50 );

		m_pButton2 = new CButton( this );
		m_pButton2->Create( TEST_DIALOG_BUTTON2, TEXT("2¹ø"), NULL, 0, false, 0, 200, 30, 120, 50, 120, 50 );

		//m_pButton3 = new CButton( this );
		//m_pButton3->Create( TEST_DIALOG_BUTTON3, TEXT("3¹ø"), NULL, 0, false, 0, 350, 30, 120, 50, 120, 50 );





		m_pDlg1 = new CTestDlg1();
		m_pDlg1->Create( this );

		m_pDlg2 = new CTestDlg2();
		m_pDlg2->Create( this );


       // m_pDlg3 = new CTestDlg3();
		//m_pDlg3->Create( this );



	}
	else
	{
		DeleteDialog();
	}

	return;
}

void CALLBACK CTestDlg::StaticCallBackDialogTest( CControllerMgr *pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl )
{
	CTestDlg *pThis = (CTestDlg *)pControllerMgr;
	pThis->CallBackDialogTest( nEvent, nControlID, pControl );
}

void CALLBACK CTestDlg::CallBackDialogTest( UINT nEvent, int nControlID, CControllerObj* pControl )
{
	cltClient *pclclient = (cltClient *)pclClient;

	switch( nControlID )
	{
	case COMMON_DIALOG_CLOSEBUTTON:
		{
			DeleteDialog();
		}
		break;
	case TEST_DIALOG_BUTTON1:
		{
			m_pDlg2->Hide();
			//m_pDlg3->Hide();
			m_pDlg1->Show();
		}
		break;
	case TEST_DIALOG_BUTTON2:
		{
			m_pDlg1->Hide();
			//m_pDlg3->Hide();
			m_pDlg2->Show();
		}
		break;
	case TEST_DIALOG_CHECKBOX:
		{
			if(  m_pCheckBox->IsCheck() )
			{

			}
			else
			{

			}
		}
		break;
	case TEST_DIALOG_RADIOBUTTON1:
		{
			if(  m_pRadioButton1->IsCheck() )
			{

			}
			else
			{

			}
		}
		break;
	case TEST_DIALOG_RADIOBUTTON2:
		{
			if(  m_pRadioButton2->IsCheck() )
			{

			}
			else
			{

			}
		}
		break;
	}

	return;
}

void CTestDlg::Hide()
{
	CDialogController::Show( false );

	return;
}

void CTestDlg::Show()
{
	CDialogController::Show( true );

	return;
}