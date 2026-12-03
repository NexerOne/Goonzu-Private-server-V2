#include "AccountDBProcess.h"
#include "AuthFrontProtocol.h"
#include "AuthGameProtocol.h"
#include "AuthUserList.h"
#include "ITZRecvBuffer.h"
#include "ITZSendBuffer.h"
#include "UserManager.h"




//KHY - 0218 - 중국 NHN 피로도 모듈 적용 - 인증모듈이 적용되어야만 한다.

AccountDBProcess::AccountDBProcess()
{
	for( int i = 0; i < DBCONNECTION_NUMBER; ++i ) {
		m_pAccountDBSession[ i ] = NULL;
	}
	

	m_accountDBManagerIP[ 0 ] = NULL;

	m_siWorkSlot = 0;

	InitializeCriticalSection( &m_cs );
}

AccountDBProcess::~AccountDBProcess()
{
	DeleteCriticalSection( &m_cs );
}

void AccountDBProcess::Init( char *szAccountDBManagerIP, UI16 usPort, char *szAccountDBIP )
{
	m_sf.CreateFactory( &m_sm, DBCONNECTION_NUMBER, 2 * 1000 * 1000, 2 * 1000 * 1000 );

	for( int i = 0; i < DBCONNECTION_NUMBER; ++i ) {
		
		m_pAccountDBSession[ i ] = m_sm.GetSession( i );
	}

	m_iocp.CreateIOCP( &m_sm, 1 );

	strcpy( m_accountDBManagerIP, szAccountDBManagerIP );
	m_accountDBManagerPort = usPort;

	memcpy( m_accountDBIP, szAccountDBIP, 20 );
	m_accountDBIP[ 19 ] = NULL;
}

void AccountDBProcess::Run()
{
	int i, j, count;

	sPacketHeader *pPacket;
	ITZSession *pSession;

	m_sm.Update();

	for( i = 0; i < DBCONNECTION_NUMBER; ++i ) {

		// 세션이 연결되지 않은 상태이면,
		if( m_pAccountDBSession[ i ]->GetState() == SESSION_STATE_NONE )
		{

			if( m_sm.Connect( i, m_accountDBManagerIP, m_accountDBManagerPort + i ) == m_pAccountDBSession[ i ] ) {
				printf( "Connect to AccontDBManager [SUCCESS]\n" );
			} else {
				printf( "Trying to connect to AccontDBManager..\n" );
			}
			
		} 
		// 세션이 성공적으로 연결된 상태이면,
		else if( m_pAccountDBSession[ i ]->GetState() == SESSION_STATE_ESTABLISHED )
		{

			count = m_pAccountDBSession[ i ]->GetRecvBuffer()->GetPacketCount();

			for( j = 0; j < count; ++j ) {


				// 버퍼에서 패킷을 하나 꺼내온다
				pPacket = (sPacketHeader *)m_pAccountDBSession[ i ]->GetRecvBuffer()->GetFirstPacket();
					
				if( pPacket != NULL ) {										
					// 패킷이 있으면,

					switch( pPacket->usCmd ) {
					case DBMSG_RESPONSE_IDNUMGET:
						{
							printf( "DBMSG_RESPONSE_IDNUMGET\n" );

							sDBResponse_IDNumGet *pRecvMsg = (sDBResponse_IDNumGet *)pPacket;

							// 응답 보내기

							sResponse_FrontAuth	sendMsg;

							sendMsg.packetHeader.usSize = sizeof( sendMsg );
							sendMsg.packetHeader.usCmd = AUTHMSG_RESPONSE_FRONTAUTH;

							sendMsg.usPacketUnique = pRecvMsg->usPacketUnique;
							sendMsg.usFrontCharID = pRecvMsg->usFrontCharID;

							// 넥슨 채널링을 위한 ID체크 -넥슨은 DB에서 ID가 변환되어 들어와야 한다.
							memcpy( sendMsg.userid, pRecvMsg->userid, 20 );
							sendMsg.userid[ 19 ] = NULL;

							sendMsg.siAuthKey = pRecvMsg->idnum;

							sendMsg.siGameMasterLevel = pRecvMsg->siGameMasterLevel;
							sendMsg.siAccountStatus = pRecvMsg->siAccountStatus;
							
							sendMsg.siBlockMode = pRecvMsg->siBlockMode;
							sendMsg.siBlockYear = pRecvMsg->siBlockYear;
							sendMsg.siBlockMonth = pRecvMsg->siBlockMonth;
							sendMsg.siBlockDay = pRecvMsg->siBlockDay;
							sendMsg.siBlockHour = pRecvMsg->siBlockHour;
							sendMsg.siBlockMin = pRecvMsg->siBlockMin;
							
							memcpy( sendMsg.szBlockReason, pRecvMsg->szBlockReason, 30 );
							sendMsg.szBlockReason[ 29 ] = NULL;

							sendMsg.bAlreadyMakeCharSwitch = pRecvMsg->bAlreadyMakeCharSwitch;

							memcpy( sendMsg.szServerName, pRecvMsg->szServerName, 20 );
							sendMsg.szServerName[ 19 ] = NULL;

							sendMsg.m_uiRealAge = pRecvMsg->m_uiRealAge;


							if( pRecvMsg->idnum > 0 ) {
								sendMsg.usResult = 0;
							} else {
								sendMsg.usResult = -pRecvMsg->idnum;
							}							

							// 감마니아 계정이라면,
							// 2008년 7월 1일 Ndoors Entertainment 서비스로 이관하면서 인증방식이 변경되어 삭제됨 - by LEEKH 2008.06.28
							//if( pRecvMsg->siAccountStatus == 2 )
							//{
							//	g_gash.AddRequestInfo( REQUESTCODE_AUTH, 
							//						   pRecvMsg->usPacketUnique, 
							//						   pRecvMsg->usFrontCharID,
							//						   pRecvMsg->userid,
							//						   pRecvMsg->userpw,
							//						   pRecvMsg->userIP,
							//						   (BYTE*)&sendMsg,
							//						   sizeof( sendMsg ) 
							//						   );

							//} else {

								g_usermanager.FrontAuth( pRecvMsg->userid, pRecvMsg->userpw, pRecvMsg->userIP, pRecvMsg->idnum, pRecvMsg->siAccountStatus );

								pSession = g_afp.GetSessionManager()->GetSession(0);

								if( pSession ) pSession->GetSendBuffer()->Write( (BYTE *)&sendMsg );	
							//}
						}
						break;
					// PCK : IOVATION 인증 (2009.02.03)
					case DBMSG_RESPONSE_ENGLISH_IDNUMGET:
						{
							printf( "DBMSG_RESPONSE_ENGLISH_IDNUMGET\n" );

							sDBResponse_English_IDNumGet *pRecvMsg = (sDBResponse_English_IDNumGet *)pPacket;

							// 응답 보내기

							sResponse_FrontAuth	sendMsg;

							sendMsg.packetHeader.usSize = sizeof( sendMsg );
							sendMsg.packetHeader.usCmd = AUTHMSG_RESPONSE_FRONTAUTH;

							sendMsg.usPacketUnique = pRecvMsg->usPacketUnique;
							sendMsg.usFrontCharID = pRecvMsg->usFrontCharID;

							memcpy( sendMsg.userid, pRecvMsg->userid, 20 );
							sendMsg.userid[ 19 ] = NULL;

							sendMsg.siAuthKey = pRecvMsg->idnum;

							sendMsg.siGameMasterLevel = pRecvMsg->siGameMasterLevel;
							sendMsg.siAccountStatus = pRecvMsg->siAccountStatus;

							sendMsg.siBlockMode = pRecvMsg->siBlockMode;
							sendMsg.siBlockYear = pRecvMsg->siBlockYear;
							sendMsg.siBlockMonth = pRecvMsg->siBlockMonth;
							sendMsg.siBlockDay = pRecvMsg->siBlockDay;
							sendMsg.siBlockHour = pRecvMsg->siBlockHour;
							sendMsg.siBlockMin = pRecvMsg->siBlockMin;

							memcpy( sendMsg.szBlockReason, pRecvMsg->szBlockReason, 30 );
							sendMsg.szBlockReason[ 29 ] = NULL;

							sendMsg.bAlreadyMakeCharSwitch = pRecvMsg->bAlreadyMakeCharSwitch;

							memcpy( sendMsg.szServerName, pRecvMsg->szServerName, 20 );
							sendMsg.szServerName[ 19 ] = NULL;

							if( pRecvMsg->idnum > 0 ) 
							{
								sendMsg.usResult = 0;
							} 
							else 
							{
								sendMsg.usResult = -pRecvMsg->idnum;
							}


							g_usermanager.FrontAuth( pRecvMsg->userid, pRecvMsg->userpw, pRecvMsg->userIP, pRecvMsg->idnum, pRecvMsg->siAccountStatus );

							pSession = g_afp.GetSessionManager()->GetSession(0);

							if( pSession ) pSession->GetSendBuffer()->Write( (BYTE *)&sendMsg );	
						}
						break;

					case DBMSG_RESPONSE_GAMEAUTH:
						{
							printf( "DBMSG_RESPONSE_GAMEAUTH\n" );

							sDBResponse_GameAuth *pRecvMsg = (sDBResponse_GameAuth *)pPacket;

							// 응답 보내기

							sResponse_GameAuth	sendMsg;

							ZeroMemory( &sendMsg, sizeof( sResponse_GameAuth ) );

							sendMsg.packetHeader.usSize = sizeof( sendMsg );
							sendMsg.packetHeader.usCmd = AUTHMSG_RESPONSE_GAMEAUTH;

							sendMsg.usCharID = pRecvMsg->usCharID;
							
							sendMsg.siGameMasterLevel = pRecvMsg->siGameMasterLevel;

							sendMsg.siBlockMode		= pRecvMsg->siBlockMode;
							sendMsg.siBlockYear		= pRecvMsg->siBlockYear;
							sendMsg.siBlockMonth	= pRecvMsg->siBlockMonth;
							sendMsg.siBlockDay		= pRecvMsg->siBlockDay;
							sendMsg.siBlockHour		= pRecvMsg->siBlockHour;
							sendMsg.siBlockMin		= pRecvMsg->siBlockMin;
							sendMsg.siAccountStatus = pRecvMsg->siAccountStatus;
							sendMsg.siDormancyState = pRecvMsg->siDormancyState;
							
							memcpy( sendMsg.szBlockReason, pRecvMsg->szBlockReason, 30 );
							sendMsg.szBlockReason[ 29 ] = NULL;

							if( pRecvMsg->idnum > 0 ) {
								sendMsg.uiIDNum = pRecvMsg->idnum;								

								// 동접수 증가
								switch(pRecvMsg->siAccountStatus)
								{
								case 4:		g_usermanager.m_HanGameJPCount++;	break;
								case 8:		g_usermanager.m_GamepotJPCount++;	break;
								case 2:		g_usermanager.m_GamaniaJPCount++;	break;
								case 10:	g_usermanager.m_NEXONJPCount++;	break;
								case 0:		g_usermanager.m_NDEJPCount++;	break;
								}
								//sendMsg.siAccountStatus = g_usermanager.GameAuth( pRecvMsg->idnum );

							} else {
								sendMsg.uiIDNum = 0;
							}

//KHY - 0218 - 중국 NHN 피로도 모듈 적용
							sendMsg.siPlayingTime = pRecvMsg->siPlayingTime;
							sendMsg.uiIDNo        = pRecvMsg->uiIDNo;		// 한게임용 IDNO - by LEEKH 2007.11.11

							printf( "CharID:%d, idnum:%d, GameMasterLevel:%d, Sex:%d, IDNo:%d PlayTime: %d, DormancyState: %d\n", 
								sendMsg.usCharID, 
								sendMsg.uiIDNum,
								sendMsg.siGameMasterLevel, 
								sendMsg.siSex, 
								sendMsg.uiIDNo,
								sendMsg.siPlayingTime, 
								sendMsg.siDormancyState );

							pSession = g_agp.GetSessionManager()->GetSession( pRecvMsg->usGameServerID );

							if( pSession->GetState() == SESSION_STATE_ESTABLISHED ) {

								if( pSession ) pSession->GetSendBuffer()->Write( (BYTE *)&sendMsg );	
							}
/*
							pSession = g_afp.GetSessionManager()->GetSession(0);

							if( pSession ) pSession->GetSendBuffer()->Write( (BYTE *)&sendMsg );	
*/
							
						}
						break;
						
					case DBMSG_RESPONSE_JOINGAME:
						{
							printf( "DBMSG_RESPONSE_JOINGAME\n" );

							sDBResponse_JoinGame *pRecvMsg = (sDBResponse_JoinGame *)pPacket;

							sResponse_FrontJoinGame sendMsg;

							sendMsg.packetHeader.usCmd = AUTHMSG_RESPONSE_FRONTJOINGAME;
							sendMsg.packetHeader.usSize = sizeof( sendMsg );

							sendMsg.usPacketUnique = pRecvMsg->usPacketUnique;
							sendMsg.usFrontCharID = pRecvMsg->usFrontCharID;

							sendMsg.siResult = pRecvMsg->siResult;

							pSession = g_afp.GetSessionManager()->GetSession(0);

							if( pSession ) pSession->GetSendBuffer()->Write( (BYTE *)&sendMsg );	
						}
						break;
	
					case DBMSG_RESPONSE_GMTOOLLOGIN:
						{
							printf( "DBMSG_RESPONSE_GMTOOLLOGIN\n" );

							sDBResponse_GMTOOLLogin *pRecvMsg = (sDBResponse_GMTOOLLogin *)pPacket;

							sResponse_GMToolAuth sendMsg;

							sendMsg.packetHeader.usCmd = AUTHMSG_RESPONSE_GMTOOLAUTH;
							sendMsg.packetHeader.usSize = sizeof( sendMsg );

							memcpy( sendMsg.userid, pRecvMsg->userid, 20 );
							sendMsg.userid[ 19 ] = NULL;

							sendMsg.siMasterLevel = pRecvMsg->siGameMasterLevel;
							sendMsg.usCharID = pRecvMsg->usCharID;

							pSession = g_agp.GetSessionManager()->GetSession( pRecvMsg->usGameServerID );
							if( pSession != NULL && pSession->GetState() == SESSION_STATE_ESTABLISHED )
							{
								pSession->GetSendBuffer()->Write( (BYTE *)&sendMsg );
							}
						}
						break;
					}

					// 처리 후 패킷을 버퍼에서 지운다
					m_pAccountDBSession[ i ]->GetRecvBuffer()->RemoveFirstPacket();

				} // if  packet

			} // for j
		
		} // if established

	} // for i

}

void AccountDBProcess::SendMsg( sPacketHeader *pPacket )
{
	EnterCriticalSection( &m_cs );

	m_siWorkSlot++;

	if( m_siWorkSlot == DBCONNECTION_NUMBER ) m_siWorkSlot = 0;

	int attempts = 0;
	while( m_pAccountDBSession[ m_siWorkSlot ]->GetState() != SESSION_STATE_ESTABLISHED ) {
		if( ++attempts >= DBCONNECTION_NUMBER ) {
			LeaveCriticalSection( &m_cs );
			return;
		}
		m_siWorkSlot++;
		if( m_siWorkSlot == DBCONNECTION_NUMBER ) m_siWorkSlot = 0;
	}

	if( m_pAccountDBSession[ m_siWorkSlot ]->GetSendBuffer() == NULL ) {
		LeaveCriticalSection( &m_cs );
		return;
	}

	m_pAccountDBSession[ m_siWorkSlot ]->GetSendBuffer()->Write( (BYTE *)pPacket);
	
	LeaveCriticalSection( &m_cs );
}
