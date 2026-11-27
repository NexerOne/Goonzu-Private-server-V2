/* ==========================================================================
클래스 :		 

작성일 :		 
작성자 :		 

변경사항 :		 

차후작업 :		
========================================================================*/
 
#pragma once

// Legacy Promoter buffer sizes preserved for compatibility
#ifndef NHNCHINAPROMOTER_MSG_SIZE
#define NHNCHINAPROMOTER_MSG_SIZE					200
#define NHNCHINAPROMOTER_LOGSEQ_SIZE				21
#define NHNCHINAPROMOTER_PROMOTER_USERID_SIZE		64
#define NHNCHINAPROMOTER_PROMOTER_CHARID_SIZE		180
#define NHNCHINAPROMOTER_NEWBIE_USERID_SIZE			64
#define NHNCHINAPROMOTER_NEWBIE_CHARID_SIZE			180
#define NHNCHINAPROMOTER_SVRID_SIZE					80
#define NHNCHINAPROMOTER_CODE_SIZE					200
#define NHNCHINAPROMOTER_AUTH_SIZE					10
#define NHNCHINAPROMOTER_URL_SIZE					1000
#endif

#include "../../Client/client.h"
#include "../../InterfaceMgr/DialogController.h"
#include "MsgType-System.h"


class NPromoter_UrlDlg : public CDialogController
{
public:

	NPromoter_UrlDlg();
	~NPromoter_UrlDlg();

	void	Create( CControllerMgr *pParent );
	void 	Destroy();
	void 	Action();

	void	Hide();
	void	Show();

	void	Request( void );
	void	SetURL( TCHAR* _pszURL );


	static void CALLBACK StatiNPromoter_UrlDlgProc( CControllerMgr *pControllerMgr, UINT nEvent, int nControlID, CControllerObj *pControl);
		   void CALLBACK NPromoter_UrlDlgProc( UINT nEvent, int nControlID, CControllerObj* pControl );

   
private:
	InterfaceFactory	m_InterfaceFactory;

	char 				m_code[NHNCHINAPROMOTER_CODE_SIZE];
	char 				m_url[NHNCHINAPROMOTER_URL_SIZE];

};
 