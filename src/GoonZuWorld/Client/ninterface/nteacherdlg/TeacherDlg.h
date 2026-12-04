#ifndef _NTEACHER_H_
#define _NTEACHER_H_

#include "../../InterfaceMgr/DialogController.h"
//#include "../../common/Father/Father.h"

class CImageStatic;
class CButton;
class CComboBox;
class CListView;
class CEdit;
class CStatic;
class CList;

class CNFatherDlg;
class CNChildDlg;

class CNTeacherDlg : public CDialogController
{
public:

	CNTeacherDlg();
	~CNTeacherDlg();

	void Create(bool bTeacherMode);

	static void CALLBACK StaticCallBackDialogNTeacherDlg( CControllerMgr *pControllerMgr, UINT nEvent, int nControlID, CControllerObj* pControl );
	void CALLBACK CallBackDialogNTeacherDlg( UINT nEvent, int nControlID, CControllerObj* pControl );

	void Show();
	void Hide();

	void Action();

	void DrawDialogFirst( SI32 ScreenRX, SI32 ScreenRY  );

//	void ChildSort(SI32 sisortdata[]);

//	static INT_PTR CALLBACK StaticDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);
//	INT_PTR CALLBACK DlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);

//	static INT_PTR CALLBACK StaticDlg2Proc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);
//	INT_PTR CALLBACK Dlg2Proc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);
public:

	bool			m_bTeacherMode;

	CNFatherDlg*	m_pNFatherDlg;
	CNChildDlg*		m_pNChildDlg;

};

#endif