#include "StrSubInfoDlg.h"

#include "../../InterfaceMgr/Interface/List.h"

#include "Char\CharManager\CharManager.h"
#include "..\..\Server\Rank\Rank.h"

#include "../../CommonLogic/MsgType.h"
#include "../../CommonLogic/MsgType-Guild.h"
#include "../../CommonLogic/MsgType-Structure.h"

//#include "../../CommonLogic/Guild/Guild.h"
//#include "../../CommonLogic/Guild/GuildRankManager.h"


#include "../Lib/JYLibFunction.h"
#include "..\..\Client\Music\Music.h"

extern cltCommonLogic* pclClient;
extern CJYLibFunction g_JYLibFunction;

NStrSubInfoDlg::NStrSubInfoDlg()
{
	m_siVillageUnique = -1;
//	m_siUnitSlot = -1;
//	m_pGuildRank = NULL;
	
}

NStrSubInfoDlg::~NStrSubInfoDlg()
{
}

void NStrSubInfoDlg::InitDlg()
{
	cltClient* pclclient = (cltClient*)pclClient;

//	m_pGuildRank = pclclient->pclGuildRankManager;

	SetControlMap( BUTTON_REFRESH, TEXT("button_refresh") );
	SetControlMap( EDITBOX_BENEFIT,TEXT("editbox_benefit"));
	SetControlMap( EDITBOX_CAPITAL,TEXT("editbox_capital"));
	SetControlMap( EDITBOX_CHIEF,TEXT("editbox_chief"));
	SetControlMap( EDITBOX_EXP,TEXT("editbox_exp"));
	SetControlMap( EDITBOX_LEVEL,TEXT("editbox_level"));
//	SetControlMap( LISTBOX_GUILDLIST,TEXT("listbox_guildlist"));


	m_bShowTaxInfo = FALSE;

//	SendRequestGuildUnitInfo();
}

void NStrSubInfoDlg::Action()
{
	if( m_pBaseDlg->m_dwActionCount % 3 ) return;

	//TCHAR buffer[256];

/*	if( m_pGuildRank->bUpdateGuildUnitInfoSwitch == TRUE )
	{
		m_pGuildRank->bUpdateGuildUnitInfoSwitch = FALSE;

		//단위 길드 정보를 보여준다.
		ShowGuildUnitListInfo();

		ShowGuildUnitInfo();
	}*/
}

void NStrSubInfoDlg::NDlgTabProc( UINT nEvent, int nControlID, CControllerObj *pControl )
{
	CASE_CONTROL( BUTTON_REFRESH )
	{
//		SendRequestGuildUnitInfo();    
	}
}