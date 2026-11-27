
#include <windows.h>
#include "../../Common/CrashHandler.h"
#include <stdio.h>
#include <conio.h>

#include "../../DBManager/AccountDBManager/AccountDBMsg.h"

#include "AccountDBProcess.h"
#include "ServerProcess.h"
#include "MasterClientProtocol.h"
#include "ServerInfo.h"
#include "VersionInfo.h"
#include "MasterMsg.h"
#include "LogFile.h"
#include "ToolsLog.h"
#include "AccessInfo.h"

#include "../../Server/FrontServer/Log.h"

#include <process.h>

#include "Wininet.h"

#include <comutil.h>
#include <tchar.h>
#include <atlcomcli.h>

#pragma comment(lib, "Wininet.lib")
#pragma comment(lib, "comsupp.lib")

void WriteConsole( HANDLE hConsole, int x, int y, char *str, ... );
void WriteConsoleAttr( HANDLE hConsole, int x, int y, int len, WORD attr );
	
void dispMainView();
void dispMainRefresh();

HANDLE g_hStdIn, g_hStdOut;
HANDLE g_hMainView;

MasterClientProtocol	g_mcp;
ServerProcess			g_sp;
AccountDBProcess		g_ap;
ServerInfo				g_serverinfo;
VersionInfo				g_versioninfo;
CAccessInfo				g_AccessInfo;
CToolsLogProcess		g_ToolsLog;

UserCountInfo			g_UserCountInfo;

UserCountInfo			g_GlobalUserCountInfo;

int						g_view;

int						g_maxUser;

DWORD					g_dwLastNewCharTick;
DWORD					g_dwLastRecordUserNum;
DWORD					g_dwLastServerUserNum;

// 일본 동접 보고용 함수

// 일본 동접 보고용 스레드

CLogPrint				g_CLogPrint;

static volatile BOOL g_bHeadlessShutdown = FALSE;
static HANDLE g_hShutdownEvent = NULL;

static BOOL WINAPI GoonZuConsoleCtrlHandler( DWORD dwCtrlType )
{
	switch( dwCtrlType )
	{
	case CTRL_C_EVENT:
	case CTRL_BREAK_EVENT:
	case CTRL_CLOSE_EVENT:
	case CTRL_SHUTDOWN_EVENT:
		g_bHeadlessShutdown = TRUE;
		return TRUE;
	default:
		return FALSE;
	}
}

static void InitHeadlessSupport( const char* pszServiceName )
{
	setvbuf( stdout, NULL, _IONBF, 0 );
	setvbuf( stderr, NULL, _IONBF, 0 );
	SetConsoleCtrlHandler( GoonZuConsoleCtrlHandler, TRUE );
	char szEvt[ 64 ];
	sprintf( szEvt, "Local\\GoonZuShutdown_%lu", GetCurrentProcessId() );
	g_hShutdownEvent = CreateEventA( NULL, TRUE, FALSE, szEvt );
	printf( "[%s] Starting (PID=%lu)\n", pszServiceName, GetCurrentProcessId() );
}

static BOOL IsShutdownSignaled()
{
	if( g_bHeadlessShutdown ) return TRUE;
	if( g_hShutdownEvent && WaitForSingleObject( g_hShutdownEvent, 0 ) == WAIT_OBJECT_0 ) return TRUE;
	return FALSE;
}

static void CleanupHeadlessSupport( const char* pszServiceName )
{
	printf( "[%s] Stopping cleanly...\n", pszServiceName );
	if( g_hShutdownEvent )
	{
		CloseHandle( g_hShutdownEvent );
		g_hShutdownEvent = NULL;
	}
}

void main()
{
	InstallCrashHandler( "MasterServer" );
	InitHeadlessSupport( "MasterServer" );
	g_dwLastNewCharTick = GetTickCount();
	g_dwLastServerUserNum = GetTickCount();

	int i;

	g_view  = 0;

	// 파일 읽기
	g_serverinfo.ReadFromFile();
	g_serverinfo.printInfo();
	
	g_versioninfo.ReadFromFile();
	g_versioninfo.printInfo();
	
	g_AccessInfo.ReadFromFile();

	g_mcp.Init();
	g_mcp.CreateThread();
	g_mcp.GetListen()->Start();	

	g_sp.Init();
	g_ap.Init( g_serverinfo.m_accountDBManagerInfo.szPrivateIP, 9100 );
	
	
	// standard console handle
	g_hStdIn = GetStdHandle( STD_INPUT_HANDLE );
	g_hStdOut = GetStdHandle( STD_OUTPUT_HANDLE );

	// create mainview screen
	g_hMainView = CreateConsoleScreenBuffer( GENERIC_READ | GENERIC_WRITE, 0, NULL, CONSOLE_TEXTMODE_BUFFER, 0 );

	SetConsoleActiveScreenBuffer( g_hMainView );

	dispMainView();

	logFile = NULL ;
	logFile = new CLogFile();

	logFile->Init();

	BOOL bRun = TRUE;

	DWORD	dwLastTick = GetTickCount() - 1000;
	DWORD	dwCurrentTick;

	BOOL	bInitMaxUser = FALSE;

	g_dwLastRecordUserNum = 0;


	// console
	while( bRun )
	{
		if( IsShutdownSignaled() ) { bRun = FALSE; break; }

		Sleep( 10 );
		
		if( GetTickCount() - g_dwLastRecordUserNum >= 2 * 60 * 1000 )
		{
			g_dwLastRecordUserNum = GetTickCount();

			int totuser = 0;

			g_serverinfo.Wait();

			for( i = 0; i < g_serverinfo.m_usWorldCount; ++i ) {
				totuser += g_serverinfo.m_gameRefresh[i].usCurrentUserNum;
			}

			g_serverinfo.Release();

			sDBRequest_RecordUserNum	sendMsg;

			ZeroMemory( &sendMsg, sizeof( sendMsg ) );

			sendMsg.packetHeader.usCmd = DBMSG_REQUEST_RECORDUSERNUM;
			sendMsg.packetHeader.usSize = sizeof( sendMsg );

			sendMsg.siUserNum = totuser;
			g_ap.GetSession()->GetSendBuffer()->Write( (BYTE *)&sendMsg );

		}


		if( GetTickCount() - g_dwLastServerUserNum >= 5 * 60 * 1000 )
		{
			g_dwLastServerUserNum = GetTickCount();
			
			g_serverinfo.Wait();

			UI16		usWorldID;
			for( i = 0; i < g_serverinfo.GetServerCount(); ++i )
			{
				usWorldID = g_serverinfo.m_serverinfo[ i ].usWorldID;

				if( usWorldID == 0 ) continue;

				sDBRequest_RecordServerUserNum	sendMsg;

				ZeroMemory( &sendMsg, sizeof( sendMsg ) );

				sendMsg.packetHeader.usCmd = DBMSG_REQUEST_RECORDSERVERUSERNUM;
				sendMsg.packetHeader.usSize = sizeof( sendMsg );

				strncpy( sendMsg.szServerName,	g_serverinfo.m_gameWorldInfo[ usWorldID - 1 ].szWorldName, sizeof(sendMsg.szServerName) );
				strncpy( sendMsg.szServerIP,	g_serverinfo.m_gameWorldInfo[ usWorldID - 1 ].gameServerInfo.szPublicIP, sizeof(sendMsg.szServerIP) );

				if(g_serverinfo.m_gameRefresh[ usWorldID - 1 ].usStatus == SERVERSTATUS_NOHEARTBEAT)
					sendMsg.siUserNum = -1;
				else
					sendMsg.siUserNum = g_serverinfo.m_gameRefresh[ usWorldID - 1 ].usCurrentUserNum;

				g_ap.GetSession()->GetSendBuffer()->Write( (BYTE *)&sendMsg );
			}

			g_serverinfo.Release();
		}
		//if( GetTickCount() - g_dwLastServerUserNum >= 5 * 60 * 1000 )
		//{
		//	g_dwLastServerUserNum = GetTickCount();

		//	g_serverinfo.Wait();

		//	for( i = 0; i < g_serverinfo.m_usWorldCount; ++i )
		//	{
		//		sDBRequest_RecordServerUserNum	sendMsg;

		//		ZeroMemory( &sendMsg, sizeof( sendMsg ) );

		//		sendMsg.packetHeader.usCmd = DBMSG_REQUEST_RECORDSERVERUSERNUM;
		//		sendMsg.packetHeader.usSize = sizeof( sendMsg );

		//		strncpy( sendMsg.szServerName,	g_serverinfo.m_gameWorldInfo[i].szWorldName, sizeof(sendMsg.szServerName) );
		//		strncpy( sendMsg.szServerIP,	g_serverinfo.m_gameWorldInfo[i].gameServerInfo.szPublicIP, sizeof(sendMsg.szServerIP) );
		//		sendMsg.siUserNum = g_serverinfo.m_gameRefresh[i].usCurrentUserNum;
		//		
		//		g_ap.GetSession()->GetSendBuffer()->Write( (BYTE *)&sendMsg );
		//	}

		//	g_serverinfo.Release();

		//}

		// 전체서버 캐릭터 생성 숫자 얻어오기 
		if( GetTickCount() - g_dwLastNewCharTick >= 3 * 60 * 1000 ) {
			g_dwLastNewCharTick = GetTickCount();

			
			sDBRequest_NewCharNum sendMsg;

			sendMsg.packetHeader.usCmd = DBMSG_REQUEST_NEWCHARNUM;
			sendMsg.packetHeader.usSize = sizeof( sendMsg );

			g_serverinfo.Wait();

			sendMsg.siCount = g_serverinfo.GetWorldCount();			

			int i, j;
			for( i = 0; i < sendMsg.siCount; ++i ) {
				strcpy( sendMsg.szServerName[ i ], g_serverinfo.m_gameWorldInfo[ i ].szWorldName );
				for( j = 0; j < strlen( sendMsg.szServerName[ i ] ); ++j ) {
					if( sendMsg.szServerName[ i ][ j ] == '(' ) {
						sendMsg.szServerName[ i ][ j ] = NULL;
						break;
					}
				}
			}

			g_serverinfo.Release();

			g_ap.GetSession()->GetSendBuffer()->Write( (BYTE *)&sendMsg );

		}


		g_sp.Run();

		g_ap.Run();


		dwCurrentTick = GetTickCount();
		if( dwCurrentTick - dwLastTick >= 1000 )
		{
			dwLastTick = dwCurrentTick;
			dispMainRefresh();
		}

		logFile->Run();


		// 최고 동접 초기화
		SYSTEMTIME systime;
		GetLocalTime( &systime );

		if( systime.wHour == 0 &&
			systime.wMinute == 0 &&
			bInitMaxUser == FALSE )
		{
			InterlockedExchange( (LPLONG)&g_maxUser, 0 );
			bInitMaxUser = TRUE;

		} else {
			bInitMaxUser = FALSE;
		}

		int totuser = 0;

		g_serverinfo.Wait();

		for( i = 0; i < g_serverinfo.m_usWorldCount; ++i ) {
			totuser += g_serverinfo.m_gameRefresh[i].usCurrentUserNum;
		}

		g_serverinfo.Release();

		if( g_maxUser < totuser ) InterlockedExchange( (LPLONG)&g_maxUser, totuser );

		if( kbhit() )
		{
			switch( getch() )
			{
			case 27:
				{
					bRun = FALSE;
					CleanupHeadlessSupport( "MasterServer" );
	if ( logFile ) delete logFile ;
					logFile = NULL ;
				}
				break;

			case 75:				// left
				{
					if( g_view == 0 ) g_view = g_serverinfo.m_usWorldCount;
					else g_view--;

					dispMainRefresh();
				}
				break;

			case 77:				// right
				{
					if( g_view == g_serverinfo.m_usWorldCount ) g_view = 0;
					else g_view++;

					dispMainRefresh();
				}
				break;

			case '1':
				{
				}
				break;
			}
		}
	}
	if ( logFile ) delete logFile ;
	logFile = NULL ;

}



// 콘솔 출력 함수
void WriteConsole( HANDLE hConsole, int x, int y, char *str, ... )
{
	DWORD dwWritten;

	COORD coord;

	coord.X = x;
	coord.Y = y;

	char buf[ 128 ];

	wvsprintf( buf, str, (LPSTR)(&str + 1) );

	WriteConsoleOutputCharacter( hConsole, buf, strlen( buf ), coord, &dwWritten );
}

void WriteConsoleAttr( HANDLE hConsole, int x, int y, int len, WORD attr )
{
	DWORD dwWritten;

	COORD coord;

	coord.X = x;
	coord.Y = y;	

	WORD att[ 128 ];

	for( int i = 0; i < len; ++i ) att[ i ] = attr;

	WriteConsoleOutputAttribute( hConsole, att, len, coord, &dwWritten );
}

void dispMainView()
{
	char buf1[ 128 ]="";
	char buf2[ 128 ]="";
	
	COORD coord = { 0, 23 };

	SetConsoleCursorPosition( g_hMainView, coord );

	WriteConsole( g_hMainView, 0, 0, "--------------------------------------------------------------------------------" );
	WriteConsole( g_hMainView, 0, 1, "Master Server" );
	WriteConsole( g_hMainView, 0, 2, "--------------------------------------------------------------------------------" );

	WriteConsoleAttr( g_hMainView, 0, 0, 80, (8 << 4) | 15 );
	WriteConsoleAttr( g_hMainView, 0, 1, 80, (8 << 4) | 15 );
	WriteConsoleAttr( g_hMainView, 0, 2, 80, (8 << 4) | 15 );

	WriteConsole( g_hMainView, 0, 3, "Compiled and linked - [DATE: %s  TIME: %s ]", __DATE__, __TIME__ );	
	WriteConsole( g_hMainView, 0, 4, "GameVersion[%d]", g_versioninfo.m_uiVersionList[ g_versioninfo.m_uiVersionCount - 1 ] );

	
	for( int i = 6; i < 21; i++ ) {
		WriteConsole( g_hMainView, 39,  i, "|" );
	}

	WriteConsole( g_hMainView, 0, 5, "--------------------------------------------------------------------------------" );
	WriteConsole( g_hMainView, 0, 7, "--------------------------------------------------------------------------------" );

	WriteConsole( g_hMainView, 0, 13, "--------------------------------------------------------------------------------" );
	WriteConsole( g_hMainView, 0, 15, "--------------------------------------------------------------------------------" );

	WriteConsole( g_hMainView, 0, 21, "--------------------------------------------------------------------------------" );

	WriteConsole( g_hMainView,  0, 23, " ESC : Quit" );
	WriteConsole( g_hMainView, 50, 23, "<- Prev Page     Next Page ->" );

	dispMainRefresh();

}

void dispServerInfo( int x, int y, int serverindex )
{
	WriteConsole( g_hMainView, x, y    , "PublicIP :                      " );
	WriteConsole( g_hMainView, x, y + 1, "PrivateIP :                     " );
	WriteConsole( g_hMainView, x, y + 2, "Agent Connection :              " );
	WriteConsole( g_hMainView, x, y + 3, "Heartbeat        :              " );

	WriteConsole( g_hMainView, x + 11, y, "%s", g_serverinfo.m_serverinfo[ serverindex ].szPublicIP );
	WriteConsole( g_hMainView, x + 12, y + 1, "%s", g_serverinfo.m_serverinfo[ serverindex ].szPrivateIP );

	if( g_sp.m_serverSession[ serverindex ]->GetState() == SESSION_STATE_ESTABLISHED ) {
		
		WriteConsole( g_hMainView, x + 19, y + 2, "Established" );
		WriteConsoleAttr( g_hMainView, x + 19, y + 2, 15, 10 );


	} else {

		WriteConsole( g_hMainView, x + 19, y + 2, "Not connected" );
		WriteConsoleAttr( g_hMainView, x + 19, y + 2, 15, 6 );
	}

	BOOL bHeartbeatOK = FALSE;
	UI16 usWorldID = g_serverinfo.m_serverinfo[ serverindex ].usWorldID;
	UI16 usServerType = g_serverinfo.m_serverinfo[ serverindex ].usServerType;

	switch( usServerType ) {
	case SERVERTYPE_FRONTSERVER:
		if( g_serverinfo.m_frontRefresh.usStatus == SERVERSTATUS_OK ) bHeartbeatOK = TRUE;
		break;

	case SERVERTYPE_AUTHSERVER:
		if( g_serverinfo.m_authRefresh.usStatus == SERVERSTATUS_OK ) bHeartbeatOK = TRUE;
		break;

	case SERVERTYPE_ACCOUNTDBMANAGER:
		if( g_serverinfo.m_accountDBManagerRefresh.usStatus == SERVERSTATUS_OK ) bHeartbeatOK = TRUE;
		break;

	case SERVERTYPE_GAMESERVER:
		if( g_serverinfo.m_gameRefresh[ usWorldID - 1 ].usStatus == SERVERSTATUS_OK ) bHeartbeatOK = TRUE;
		break;

	case SERVERTYPE_GAMEDBMANAGER:
		if( g_serverinfo.m_gameDBManagerRefresh[ usWorldID - 1 ].usStatus == SERVERSTATUS_OK ) bHeartbeatOK = TRUE;
		break;
	}

	if( bHeartbeatOK ) {
		
		WriteConsole( g_hMainView, x + 19, y + 3, "OK" );
		WriteConsoleAttr( g_hMainView, x + 19, y + 3, 15, 10 );


	} else {

		WriteConsole( g_hMainView, x + 19, y + 3, "No Heartbeat" );
		WriteConsoleAttr( g_hMainView, x + 19, y + 3, 15, 6 );
	}



}


void dispMainRefresh()
{

	if( g_view == 0 ) {
		
		WriteConsole( g_hMainView,  0,  6, "FrontServer     " );
		WriteConsole( g_hMainView, 41,  6, "AuthServer      " );
		WriteConsole( g_hMainView,  0, 14, "AccountDBManager" );
		WriteConsole( g_hMainView, 41, 14, "AccountDB       " );

		dispServerInfo(  0,  8, 0 );
		dispServerInfo( 41,  8, 1 );
		dispServerInfo(  0, 16, 2 );
		dispServerInfo( 41, 16, 3 );

	} else {

		WriteConsole( g_hMainView,  0,  6, "WorldInfo       " );
		WriteConsole( g_hMainView, 41,  6, "GameServer      " );
		WriteConsole( g_hMainView,  0, 14, "GameDBManager   " );
		WriteConsole( g_hMainView, 41, 14, "GameDB          " );
  
		WriteConsole( g_hMainView,  0,  8, "WorldID :                              " );
		WriteConsole( g_hMainView,  0,  9, "WorldName :                            " );
		WriteConsole( g_hMainView,  0, 10, "                                       " );
		WriteConsole( g_hMainView,  0, 11, "OpenDate :                             " );
		WriteConsoleAttr( g_hMainView, 0, 11, 39, 7 );

		WriteConsole( g_hMainView,  10,  8, "%d", g_serverinfo.m_gameWorldInfo[ g_view - 1 ].usWorldID );
		WriteConsole( g_hMainView,  12,  9, "%s", g_serverinfo.m_gameWorldInfo[ g_view - 1 ].szWorldName );
		WriteConsole( g_hMainView,  11,  11, "%s", g_serverinfo.m_gameWorldInfo[ g_view - 1 ].szOpenDate );

		dispServerInfo( 41,  8, (g_view * 3) + 1 );
		dispServerInfo(  0, 16, (g_view * 3) + 2 );
		dispServerInfo( 41, 16, (g_view * 3) + 3 ); 
	}

	if( g_ap.GetSession()->GetState() == SESSION_STATE_ESTABLISHED ) {
		WriteConsole( g_hMainView, 0, 22, " AccountDBManager: Established  " );
	} else {
		WriteConsole( g_hMainView, 0, 22, " AccountDBManager: Not Connected" );
	}


	WriteConsole( g_hMainView, 70, 22, "[%d/%d]", g_view + 1, g_serverinfo.m_usWorldCount + 1 );
}

