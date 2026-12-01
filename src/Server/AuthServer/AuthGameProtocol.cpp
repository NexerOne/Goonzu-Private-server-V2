#include "AuthGameProtocol.h"
#include "AuthUserList.h"
#include "AccountDBProcess.h"
#include "UserManager.h"
#include "../FrontServer/Log.h"



extern CLogPrint			g_CLogPrint;
extern BOOL					g_bRun;

//extern bool GamePotReport(int nCount);
//extern BOOL HTTPHangameRTA(int Count);


//KHY - 0204 -  중국 PurpleAuth 인증 모듈

	//KHY - 0218 - 중국 NHN 피로도 모듈 적용 - 인증모듈이 적용되어야만 한다.


AuthGameProtocol::AuthGameProtocol()
{
//	m_kUpdateTimer_GamepotJP.Init(60 * 1000);
//	m_kUpdateTimer_HangameJP.Init(10 * 60 * 1000);
}

AuthGameProtocol::~AuthGameProtocol()
{
	
}

void AuthGameProtocol::Init(UI16 usGameServerListenPort)
{
	m_SF.CreateFactory( GetSessionManager(), 30, 5 * 1000 * 1000, 5 * 1000 * 1000 );
	
	GetNetIOCP()->CreateIOCP( GetSessionManager(), 1 );

	GetListen()->CreateListen( GetSessionManager(), usGameServerListenPort );
	
	SetFPS( 200 );

//	m_kUpdateTimer_GamepotJP.SetActive(true, ::GetTickCount());
//	m_kUpdateTimer_HangameJP.SetActive(true, ::GetTickCount());
}


void AuthGameProtocol::LogOut( ITZSession *pSession )
{
	
}

void AuthGameProtocol::SessionProc( ITZSession *pSession )
{

	int count = pSession->GetRecvBuffer()->GetPacketCount();

	for( int i = 0; i < count; ++i ) {

		// 버퍼에서 패킷을 하나 꺼내온다 
		sPacketHeader *pPacket = (sPacketHeader *)( pSession->GetRecvBuffer()->GetFirstPacket() );
																								
		if( pPacket == NULL ) return;										// 패킷이 없으면 나간다
		
		// 패킷 커맨드에 따른 처리
		switch( pPacket->usCmd ) {

		case AUTHMSG_REPORT_GAMEHEARTBEAT:
			{
			}
			break;

		case AUTHMSG_REQUEST_GAMEAUTH:
			{
				printf( "Request user auth from GameServer\n" );

				// 커맨드에 따른 메시지 구조체 캐스팅
				sRequest_GameAuth	*pRecvMsg = (sRequest_GameAuth *)pPacket;

				// AccountDBManager로 인증 요청
				sDBRequest_GameAuth	sendMsg;

				sendMsg.packetHeader.usCmd = DBMSG_REQUEST_GAMEAUTH;
				sendMsg.packetHeader.usSize = sizeof( sendMsg );

				sendMsg.usGameServerID = pSession->m_usIndex;
				sendMsg.usCharID = pRecvMsg->usCharID;

				sendMsg.idnum = pRecvMsg->siAuthKey;

				memcpy( sendMsg.userid, pRecvMsg->userid, 20 );
				sendMsg.userid[ 19 ] = NULL;

				memcpy( sendMsg.userpw, pRecvMsg->userpw, 20 );
				sendMsg.userpw[ 19 ] = NULL;

				sendMsg.siPlayingTime = -1;

				g_accountDB.SendMsg( (sPacketHeader *)&sendMsg );

				printf( "IDNUM:%d, ID:%s, PW:%s\n", sendMsg.idnum, sendMsg.userid, sendMsg.userpw );
			}
			break;

		case AUTHMSG_REQUEST_HANAUTH_GAMEAUTH:
			{
			}
			break;

		case AUTHMSG_REQUEST_TAIWAN_GAMEAUTH:
			{
			}
			break;

		case AUTHMSG_REQUEST_GAMELOGOUT:
			{
				printf( "Request user logout from GameServer\n" );
				
				sRequest_GameLogout	*pRecvMsg = (sRequest_GameLogout *)pPacket;

//KHY - 0218 - 중국 NHN 피로도 모듈 적용 - 플레이 타임 저장.

				SI32 siAccountStatus = 0;

				if( _tcsstr(pRecvMsg->szAccountID, TEXT("@HG")) != NULL )
					siAccountStatus = 4;
				else if( _tcsstr(pRecvMsg->szAccountID, TEXT("@GP")) != NULL )
					siAccountStatus = 8;

				// 동접수 감소
				switch(siAccountStatus)
				{
				case 2:		g_usermanager.m_GamaniaJPCount--;	break;
				case 4:		g_usermanager.m_HanGameJPCount--;	break;
				case 8:		g_usermanager.m_GamepotJPCount--;	break;
				case 10:	g_usermanager.m_NEXONJPCount--;	break;
				case 0:		g_usermanager.m_NDEJPCount--;	break;
				}

				g_usermanager.GameLogOut( pRecvMsg->uiIDNum );
			}
			break;
			
		case AUTHMSG_REQUEST_HANAUTH_GAMERUNAUTH:
			{
			}
			break;

		case AUTHMSG_REQUEST_GMTOOLAUTH:
			{
				printf( "Request GMTOOL auth from GameServer\n" );

				// 커맨드에 따른 메시지 구조체 캐스팅
				sRequest_GMToolAuth*	pRecvMsg = (sRequest_GMToolAuth *)pPacket;

				// AccountDBManager로 인증 요청
				sDBRequest_GMTOOLLogin	sendMsg;

				sendMsg.packetHeader.usCmd = DBMSG_REQUEST_GMTOOLLOGIN;
				sendMsg.packetHeader.usSize = sizeof( sendMsg );

				sendMsg.usGameServerID = pSession->m_usIndex;
				sendMsg.usCharID = pRecvMsg->usCharID;

				memcpy( sendMsg.userid, pRecvMsg->userid, 20 );
				sendMsg.userid[ 19 ] = NULL;

				memcpy( sendMsg.userpw, pRecvMsg->userpw, 20 );
				sendMsg.userpw[ 19 ] = NULL;

				g_accountDB.SendMsg( (sPacketHeader *)&sendMsg );

				printf( "ID:%s, PW:%s, CharID:%d \n", sendMsg.userid, sendMsg.userpw, sendMsg.usCharID );
			}
			break;
		}

		pSession->GetRecvBuffer()->RemoveFirstPacket();
	}
}

void AuthGameProtocol::Update()
{
/*	if( m_kUpdateTimer_GamepotJP.IsTimed(::GetTickCount()) == true )
	{
		GamePotReport(g_usermanager.m_GamepotJPCount);
	}

	if( m_kUpdateTimer_HangameJP.IsTimed(::GetTickCount()) == true )
	{
		HTTPHangameRTA(g_usermanager.m_HanGameJPCount);
	}*/
}
