
#include "../../Common/CommonHeader.h"
#include "../../CommonLogic/CommonLogic.h"
#include "DevTool/DevServerInfo/DevServerInfo.h"
#include "../Server.h"

#include "MinisterBase.h"
#include "Minister-Yezo.h"

#include "../../CommonLogic/MsgRval-Define.h"
#include "DBMsg.h"
#include "DBMsg-System.h"
#include "../CommonLogic/MsgType-System.h"
#include "../../Common/Letter/Letter.h"

//-------------------------------------
// Common
//-------------------------------------
#include "PersonInfo.h"
#include "Char\CharManager\CharManager.h"

extern cltCommonLogic* pclClient;

CMinisterYezo::CMinisterYezo() : CMinisterBase()
{

	m_siJapanSwordSolNum	= 10;	// 이도왜구 설정 수	KIND_JAPANSWORDSOL
	m_siJapanGunSolNum		= 10;	// 조총왜구 설정 수	KIND_JAPANGUNSOL
	m_siJapanCommanderNum	= 0;	// 왜구장수 설정 수 KIND_JAPANCOMMANDER
	m_siJapanPorterNum		= 0;	// 잠꾼왜구 설정 수 KIND_JAPANPORTERSOL
	
	m_siWarVillageUnique	= 1;	// 짐꾼왜구가 쳐들어갈 마을 유니크

	//cyj memset(m_stYezoAngelList,0,sizeof(YezoAngelList) * MAX_YEZO_ANGELLIST);
	//cyj memset(m_stYezoAngelApplyerList,0,sizeof(YezoAngelList) * MAX_YEZO_ANGELLIST);
}

CMinisterYezo::~CMinisterYezo()
{
}


void CMinisterYezo::InitializeDB()
{
	// 예조의 정보를 요청한다.
	sDBRequest_GetYezoInfo clMsg;
	((cltServer *)pclClient)->pclGameDBProcess->SendMsg((sPacketHeader *)&clMsg);

	// 예조의 정보중 수호천사 신청자 리스트를 요청한다.
	sDBRequest_GetAngelApplyerList clMsg2;
	((cltServer *)pclClient)->pclGameDBProcess->SendMsg((sPacketHeader *)&clMsg2);

	// 예조의 정보중 수호천사 리스트를 요청한다.
	sDBRequest_GetAngelList clMsg3;
	((cltServer *)pclClient)->pclGameDBProcess->SendMsg((sPacketHeader *)&clMsg3);
}

void  CMinisterYezo::DoMsg_DBMsgResponse_GetMinisterInfo(sPacketHeader* pPacket)
{
	sDBResponse_GetYezoInfo* pclMsg = (sDBResponse_GetYezoInfo *)pPacket;
	
	if(pclMsg->siResult)
	{
		StringCchCopy(m_szAccountID, MAX_PLAYER_NAME, pclMsg->MinisterBase.m_szAccountID);
		StringCchCopy(m_szPersonName,	MAX_PLAYER_NAME, pclMsg->MinisterBase.m_szPersonName);
		StringCchCopy(m_szGreeting,	256, pclMsg->MinisterBase.m_szGreeting);

		m_siJapanSwordSolNum	= pclMsg->siJapanSwordSolNum;
		if ( m_siJapanSwordSolNum < 10 || m_siJapanSwordSolNum > 15000 )
			m_siJapanSwordSolNum = 10 ;
		m_siJapanGunSolNum		= pclMsg->siJapanGunSolNum;
		if ( m_siJapanGunSolNum < 10 || m_siJapanGunSolNum > 15000 )
			m_siJapanGunSolNum = 10 ;
		m_siJapanCommanderNum	= pclMsg->siJapanCommanderNum;
		if ( m_siJapanCommanderNum < 0 || m_siJapanCommanderNum > 1000 )
			m_siJapanCommanderNum = 0 ;
		m_siJapanPorterNum		= pclMsg->siJapanPorterNum;
		if ( m_siJapanPorterNum < 0 || m_siJapanPorterNum > 3000 )
			m_siJapanPorterNum = 0 ;
		m_siWarVillageUnique		= pclMsg->siWarVillageUnique;
		if ( m_siWarVillageUnique <= 0 || m_siWarVillageUnique > CUR_VILLAGE_LIMIT )
			m_siWarVillageUnique = 1 ;
	}
	pclClient->pclserverinfoDlg->OnServerInfoDialog(TEXT("sDBResponse_GetYezoInfo"));
}


void CMinisterYezo::DoMsg_GameMsgRequest_GetMinisterInfo(SI32 siID)
{
	CMinisterBase *pMinister = (CMinisterBase* )(this);

	cltGameMsgResponse_GetYezoInfo	clinfo(pMinister, m_siJapanSwordSolNum, m_siJapanGunSolNum, m_siJapanCommanderNum,m_siJapanPorterNum,m_siWarVillageUnique);
	cltMsg clMsg(GAMEMSG_RESPONSE_GETYEZOINFO, sizeof(clinfo), (BYTE*)&clinfo);
	((cltServer *)pclClient)->pclCM->CR[siID]->SendNetMsg((sPacketHeader*)&clMsg);

}

// Client에서 예조의 정보 새로 설정하기를 원하면 서버에서는 DB에 정보 설정을 요청한다.
void CMinisterYezo::DoMsg_GameMsgRequest_SetMinisterInfo(cltMsg* pclMsg, SI32 siID)
{
	cltGameMsgRequest_SetYezoInfo *pclinfo = (cltGameMsgRequest_SetYezoInfo*)pclMsg->cData;
	
	sDBRequest_SetYezoInfo clMsg(siID, ((cltServer *)pclClient)->pclCM->CR[siID]->pclCI->GetPersonID(),
		pclinfo->szGreeting, pclinfo->siJapanSwordSolNum, pclinfo->siJapanGunSolNum, pclinfo->siJapanCommanderNum,pclinfo->siJapanPorterNum,pclinfo->siWarVillageUnique);

	((cltServer *)pclClient)->pclGameDBProcess->SendMsg((sPacketHeader *)&clMsg);
}

// DB에서 정보의 쓰기가 완료되면 Client에게 다시 전송하여준다.
void CMinisterYezo::DoMsg_DBMsgResponse_SetMinisterInfo(sPacketHeader* pPacket)
{
	sDBResponse_SetYezoInfo* pclMsg = (sDBResponse_SetYezoInfo*)pPacket;

	SI32 id = pclMsg->usCharID;
	if(((cltServer *)pclClient)->pclCM->IsAlive(id) == false)return ;
	
	if(pclMsg->siResult == 1)
	{
		// 동일인이라면 
		if(((cltServer *)pclClient)->pclCM->CR[id]->pclCI->GetPersonID() == pclMsg->siPersonID)
		{
			StringCchCopy(m_szAccountID,	MAX_PLAYER_NAME, pclMsg->MinisterBase.m_szAccountID);
			StringCchCopy(m_szPersonName,	MAX_PLAYER_NAME, pclMsg->MinisterBase.m_szPersonName);
			StringCchCopy(m_szGreeting,	256, pclMsg->MinisterBase.m_szGreeting);
			
			m_siJapanSwordSolNum	= pclMsg->siJapanSwordSolNum;
			m_siJapanGunSolNum		= pclMsg->siJapanGunSolNum;		
			m_siJapanCommanderNum	= pclMsg->siJapanCommanderNum;
			m_siJapanPorterNum		= pclMsg->siJapanPorterNum;

			m_siWarVillageUnique	= pclMsg->siWarVillageUnique;
		}
		
		if(pclClient->IsWhereServiceArea(ConstSwitch_NewLog)) 
		{
			// [로그추가 : 황진성 2007. 10. 4] // 예조설정.
			// param1 == 이도왜구 설정 수, param2 == 조총왜구 설정 수, param3 == 왜구장수 설정 수 , param4 == 짐꾼왜구 설정 수,	
			// pszParam1 == 계정. pszParam2 == 이름.	
			cltServer * pclserver = (cltServer*)pclClient;
			pclserver->SendLog_WriteLogToDB(LOGCOMMAND_TYPE_MINISTER, LOGCOMMAND_INDEX_MINISTER_YEZO_SET, 
				0, (cltCharServer*)pclClient->pclCM->CR[id], NULL, 0, 0, 0, NULL, 0, 0, 0, pclMsg->siWarVillageUnique, 0, 0, 
				pclMsg->siJapanSwordSolNum,  pclMsg->siJapanGunSolNum, 
				pclMsg->siJapanCommanderNum, pclMsg->siJapanPorterNum, 0, 
				pclMsg->MinisterBase.m_szAccountID,		 pclMsg->MinisterBase.m_szPersonName);
		}
	}
	else
	{
		((cltServer*)pclClient)->SendServerResponseMsg(0, SRVAL_MINISTER_FAIL_SETYEZOINFO,  0, 0, id);
	}
	
	// 정보를 요청했을때와 같이 돌려준다.
	DoMsg_GameMsgRequest_GetMinisterInfo(id);

}

