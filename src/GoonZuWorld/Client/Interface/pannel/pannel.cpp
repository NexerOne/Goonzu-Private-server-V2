//---------------------------------
// 2005/10/3 김광명
//---------------------------------
#include <CommonLogic.h>
#include "Pannel.h"
#include <Graphic.h>
#include <Graphic_Capsule.h>

#include "../../Client.h"

#include "Char\CharManager\CharManager.h"

#include "Interface/pannel/NPannel_DateMoneyDlg.h"
#include "Interface/pannel/NPannel_CharStatusDlg.h"
#include "Interface/pannel/NPannel_SummonDlg.h"
#include "Interface/pannel/NPannel_OrganDlg.h"
#include "Interface/pannel/NPannel_SoulGuardDlg.h"

#include "../Client/ninterface/NGMInfo/NGMInfoDlg.h"
#include "../Client/ninterface/nsoundonoffdlg/NSoundOnOffDlg.h"


extern cltCommonLogic* pclClient;

cltPannel::cltPannel( SI32 siDrawStartX, SI32 siDrawStartY )
{
	// 그릴 시작 위치를 받아온다
	m_siDrawStartX = siDrawStartX;
	m_siDrawStartY = siDrawStartY;

}

cltPannel::~cltPannel()
{
}


void cltPannel::SetszDate(TCHAR* szDate)
{
	if ( szDate == NULL )
	{
		return;
	}

	StringCchCopy(m_szDate, PANNEL_MAX_STRING_SIZE, szDate);

	m_szDate[PANNEL_MAX_STRING_SIZE-1] = '\0';
}

void cltPannel::Draw( LPDIRECTDRAWSURFACE7 lpsurface,  SI32 siRealX,  SI32 siRealY, SI32 siRandomX,  SI32 siRandomY )
{
	cltClient* pclclient = (cltClient *)pclClient;
	if ( pclclient == NULL )
	{
		return;
	}

	// 관전 모드일 경우 보여주지 않는다
	if( pclclient->bWatchModeSwitch )
	{
		if ( pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ] != NULL )
		{
			((CNPannel_DateMoneyDlg*)pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ])->Hide();
		}

		if ( pclclient->m_pDialog[ PANNEL_CHARSTATUS_DLG ] != NULL )
		{
			((CNPannel_CharStatusDlg*)pclclient->m_pDialog[ PANNEL_CHARSTATUS_DLG ])->Hide();
		}

		if ( pclclient->m_pDialog[ PANNEL_SUMMON_DLG ] != NULL )
		{
			((CNPannel_SummonDlg*)pclclient->m_pDialog[ PANNEL_SUMMON_DLG ])->Hide();
		}

		if ( pclclient->m_pDialog[ PANNEL_ORGAN_DLG ] != NULL )
		{
			((CNPannel_OrganDlg*)pclclient->m_pDialog[ PANNEL_ORGAN_DLG ])->Hide();
		}

		if ( pclclient->m_pDialog[ PANNEL_SOULGUARD_DLG ] != NULL )
		{
			((CNPannel_SoulGuardDlg*)pclclient->m_pDialog[ PANNEL_SOULGUARD_DLG ])->Hide();
		}
			
		return;
	}

	cltCharClient* pclChar = (cltCharClient*)pclClient->pclCM->CR[1];
	if ( pclChar == NULL )
	{
		return;
	}

	// 판넬 시작 위치
	SI32 siPannelX	= m_siDrawStartX + /*siRealX*/ + siRandomX;
	SI32 siPannelY	= m_siDrawStartY + /*siRealY*/ + siRandomY;

	// 날짜,돈 시작위치
	SI32 siDateMoneyStartX	= siPannelX + 2;
	SI32 siDateMoneyStartY	= siPannelY + 1;
	// 캐릭터 정보 시작위치
	SI32 siCharStatusStartX = siPannelX + 2;
	SI32 siCharStatusStartY = siPannelY + 23;
	// 소환수 정보 시작위치
	SI32 siSummonStartX		= siPannelX + 2;
	SI32 siSummonStartY		= siPannelY + 104;
	// 내장기관 정보 시작위치
	SI32 siOrganStartX		= siPannelX + 136;
	SI32 siOrganStartY		= siPannelY + 104;
	// 수호정령 정보 시작위치
	SI32 siSoulGuardStartX	= siPannelX + 2;
	SI32 siSoulGuardStartY	= siPannelY + 184;


	//---------------------------------------------------------------
	//	날짜와 돈 출력
	//---------------------------------------------------------------
	GMONEY	gmMoney							= pclChar->pclCI->clIP.GetMoney();
	TCHAR	szMoney[PANNEL_MAX_STRING_SIZE]	= TEXT("");
	TCHAR*	pText							= GetTxtFromMgr(4837);

	g_JYLibFunction.SetNumUnit( gmMoney, szMoney, PANNEL_MAX_STRING_SIZE, pText );

	
	if ( pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ] == NULL )
	{
		pclclient->CreateInterface( PANNEL_DATEMONEY_DLG );
		((CNPannel_DateMoneyDlg*)pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ])->SetX( siDateMoneyStartX );
		((CNPannel_DateMoneyDlg*)pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ])->SetY( siDateMoneyStartY );
	}

	((CNPannel_DateMoneyDlg*)pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ])->SetDateMoney( m_szDate, szMoney );
	if ( ((CNPannel_DateMoneyDlg*)pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ])->IsShow() == false )
	{
		((CNPannel_DateMoneyDlg*)pclclient->m_pDialog[ PANNEL_DATEMONEY_DLG ])->Show();
	}


	//---------------------------------------------------------------
	//	캐릭터 정보
	//---------------------------------------------------------------
	if ( pclclient->m_pDialog[ PANNEL_CHARSTATUS_DLG ] == NULL )
	{
		pclclient->CreateInterface( PANNEL_CHARSTATUS_DLG );
		((CNPannel_CharStatusDlg*)pclclient->m_pDialog[ PANNEL_CHARSTATUS_DLG ])->SetX( siCharStatusStartX );
		((CNPannel_CharStatusDlg*)pclclient->m_pDialog[ PANNEL_CHARSTATUS_DLG ])->SetY( siCharStatusStartY );
	}

	if ( ((CNPannel_CharStatusDlg*)pclclient->m_pDialog[ PANNEL_CHARSTATUS_DLG ])->IsShow() == false )
	{
		((CNPannel_CharStatusDlg*)pclclient->m_pDialog[ PANNEL_CHARSTATUS_DLG ])->Show();
	}

	
	//---------------------------------------------------------------
	//	소환수
	//---------------------------------------------------------------
	CNPannel_SummonDlg *pclSummonDlg = (CNPannel_SummonDlg*)pclclient->m_pDialog[ PANNEL_SUMMON_DLG ];
	if ( pclSummonDlg == NULL )
	{
		pclclient->CreateInterface( PANNEL_SUMMON_DLG );
		pclSummonDlg = (CNPannel_SummonDlg*)pclclient->m_pDialog[ PANNEL_SUMMON_DLG ];

		if ( pclSummonDlg == NULL )
		{
			return;
		}

		pclSummonDlg->SetX( siSummonStartX );
		pclSummonDlg->SetY( siSummonStartY );
	}

	if ( pclSummonDlg->GetShowDialog() == false )
	{
		pclSummonDlg->Hide();
	}
	else if ( pclSummonDlg->IsShow() == false )
	{
		pclSummonDlg->Show();
	}

	//---------------------------------------------------------------
	//	내장기관
	//---------------------------------------------------------------
	CNPannel_OrganDlg *pclOrganDlg = (CNPannel_OrganDlg*)pclclient->m_pDialog[ PANNEL_ORGAN_DLG ];
	if ( pclOrganDlg == NULL )
	{
		pclclient->CreateInterface( PANNEL_ORGAN_DLG );

		pclOrganDlg = (CNPannel_OrganDlg*)pclclient->m_pDialog[ PANNEL_ORGAN_DLG ];
		if ( pclOrganDlg == NULL )
		{
			return;
		}
		pclOrganDlg->SetX( siOrganStartX );
		pclOrganDlg->SetY( siOrganStartY );
	}

	if(((CNSoundOnOffDlg*)pclclient->m_pDialog[ NSOUNDONOFF_DLG ])->m_bOrganPannelShow == false )
	{
		pclOrganDlg->Hide();
	}
	else if ( pclOrganDlg->IsShow() == false ) 
	{
		pclOrganDlg->Show();
	}

	//---------------------------------------------------------------
	//	수호정령
	//---------------------------------------------------------------
	CNPannel_SoulGuardDlg* pclSoulGuardDlg = (CNPannel_SoulGuardDlg*)pclclient->m_pDialog[ PANNEL_SOULGUARD_DLG ];
	if ( pclSoulGuardDlg == NULL )
	{
		pclclient->CreateInterface( PANNEL_SOULGUARD_DLG );
		pclSoulGuardDlg = (CNPannel_SoulGuardDlg*)pclclient->m_pDialog[ PANNEL_SOULGUARD_DLG ];

		if ( pclSoulGuardDlg )
		{
			pclSoulGuardDlg->SetX( siSoulGuardStartX );
			pclSoulGuardDlg->SetY( siSoulGuardStartY );
		}
	}
	else
	{
		if ( pclSoulGuardDlg->GetShowDialog() == false )
		{
			pclSoulGuardDlg->Hide();
		}
		else if ( pclSoulGuardDlg->IsShow() == false )
		{
			pclSoulGuardDlg->Show();
		}
	}

	//---------------------------------------------------------------
	//	GM Info
	//---------------------------------------------------------------
	if ( pclclient->pclCM->CR[1]->GetGameMasterLevel() >= BASIC_GAMEMASTER_LEVEL )
	{
		if ( pclclient->m_pDialog[ NGMINFO_DLG ] == NULL )
		{
			pclclient->CreateInterface( NGMINFO_DLG );
		}
	}

	//---------------------------------------------------------------
	//	내구도 경고창
	//---------------------------------------------------------------
	if ( pclclient->IsCountrySwitch(Switch_NewDurability) )
	{
		if ( NULL == pclclient->m_pDialog[NWARNDURABILITY_DLG] )
		{
			pclclient->CreateInterface( NWARNDURABILITY_DLG );
		}
	}
}


