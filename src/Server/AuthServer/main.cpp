#include <stdio.h>
#include "../../Common/CrashHandler.h"
#include <conio.h>
#include <time.h>

#include "AuthServer.h"
#include "AuthFrontProtocol.h"
#include "AuthGameProtocol.h"
#include "AuthUserList.h"
#include "AccountDBProcess.h"
#include "AgentProcess.h"
#include "UserManager.h"
#include "../FrontServer/Log.h"


#include "ITZList.h"


//KHY - 0204 -  중국 PurpleAuth 인증 모듈


void WriteConsole( HANDLE hConsole, int x, int y, char *str, ... );
void WriteConsoleAttr( HANDLE hConsole, int x, int y, int len, WORD attr );

void dispInitView();
void dispMainView();
void dispMainRefresh();

HANDLE g_hStdIn, g_hStdOut;
HANDLE g_hMainView;


AccountDBProcess	g_accountDB;
AuthGameProtocol	g_agp;
AuthFrontProtocol	g_afp;
AgentProcess		g_agent;
CUserManager		g_usermanager;

BOOL				g_bInitReady;							// 초기화 준비가 됨 
BOOL				g_bInitComplete;						// 초기화 완료 됨 

SI32				g_siServerID;


CLogPrint			g_CLogPrint;

BOOL				g_bRun;

char				g_szServiceArea[12];
char				g_szServiceMode[8];

//--------------------------------------------------------------------------------------------------
// MINI DUMP - by LEEKH 2007.11.15 - 아틀란티카팀에서 가르쳐준 덤프 생성
//--------------------------------------------------------------------------------------------------
#if defined (USE_MINIDUMP)

LPCSTR MiniDumper::m_szAppName;

MiniDumper::MiniDumper()
{
	m_szAppName = "GoonZu";

	::SetUnhandledExceptionFilter( TopLevelFilter );
}

MiniDumper::~MiniDumper(void)
{
}

LONG MiniDumper::TopLevelFilter( struct _EXCEPTION_POINTERS* exceptioninfo )
{
	LONG retval  = EXCEPTION_CONTINUE_SEARCH;
	HWND hParent = NULL; 

	HMODULE hDll = NULL;
	char dbghelp[_MAX_PATH];

	if( GetModuleFileName( NULL, dbghelp, _MAX_PATH ))
	{
		char* pSlash = _tcsrchr( dbghelp, '\\' );
		if( pSlash )
		{
			_tcscpy( pSlash + 1, "DBGHELP.DLL" );
			hDll = ::LoadLibrary( dbghelp );
		}
	}

	if( hDll == NULL )
		hDll = ::LoadLibrary( "DBGHELP.DLL" );

	LPCTSTR result = NULL;

	if( hDll )
	{
		MINIDUMPWRITEDUMP pDump = ( MINIDUMPWRITEDUMP )::GetProcAddress( hDll, "MiniDumpWriteDump" );

		if( pDump )
		{
			TCHAR szDumpFileName[MAX_PATH];

			if ( true )
			{
				// 저장파일명 셋팅
				SYSTEMTIME st_Time;
				GetLocalTime(&st_Time);

				StringCchPrintf(szDumpFileName, sizeof(szDumpFileName), TEXT("C:\\GoonZuDump\\AuthServer_%04d%02d%02d_%02d%02d%02d.dmp"), 
					st_Time.wYear, st_Time.wMonth, st_Time.wDay, st_Time.wHour, st_Time.wMinute, st_Time.wSecond );

				CreateDirectory("C:\\GoonZuDump",NULL);
			}

			HANDLE hFile = NULL;
			if(_tcslen(szDumpFileName) > 0)
			{
				// 덤프파일 생성
				hFile = ::CreateFile( szDumpFileName, 
					GENERIC_WRITE, 
					FILE_SHARE_WRITE, 
					NULL, 
					CREATE_ALWAYS,
					FILE_ATTRIBUTE_NORMAL, NULL );
			}

			if( hFile != INVALID_HANDLE_VALUE )
			{

				_MINIDUMP_EXCEPTION_INFORMATION ExInfo;

				ExInfo.ThreadId			 = ::GetCurrentThreadId();
				ExInfo.ExceptionPointers = exceptioninfo;
				ExInfo.ClientPointers	 = NULL;

				// write the dump
				BOOL bOK = pDump( GetCurrentProcess(), GetCurrentProcessId(), hFile, MiniDumpNormal, &ExInfo, NULL, NULL );

				::CloseHandle( hFile );
			}
		}
	}
	return retval;
}

#endif
//--------------------------------------------------------------------------------------------------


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
#if defined (USE_MINIDUMP)
	MiniDumper		GoonZuDump;
#endif

	// webservice-
	InstallCrashHandler( "AuthServer" );
	InitHeadlessSupport( "AuthServer" );
	CoInitialize(NULL);

	// 한게임 서비스 파일 읽기

	dispInitView();

	g_bInitReady = FALSE;
	g_bInitComplete = FALSE;


//KHY - 0204 -  중국 PurpleAuth 인증 모듈 		//서버 - 초기화

	// 초기화
	//g_agp.Init(); 
	//g_afp.Init();

	g_agent.Init( "127.0.0.1", 6400 );

	//g_agp.CreateThread();
	//g_afp.CreateThread();

	// GASH
	// 2008년 7월 1일 Ndoors Entertainment 서비스로 이관하면서 인증방식이 변경되어 삭제됨 - by LEEKH 2008.06.28

	//g_gash.Init( 1024, "192.168.6.13" );
	//g_gash.Init( 1024, "127.0.0.1" );
	//g_gash.CreateThread();
	
	// standard console handle
	g_hStdIn = GetStdHandle( STD_INPUT_HANDLE );
	g_hStdOut = GetStdHandle( STD_OUTPUT_HANDLE );

	// create mainview screen
	g_hMainView = CreateConsoleScreenBuffer( GENERIC_READ | GENERIC_WRITE, 0, NULL, CONSOLE_TEXTMODE_BUFFER, 0 );

//	SetConsoleActiveScreenBuffer( g_hMainView );

	dispMainView();


//	BOOL bRun = TRUE;

	g_bRun = TRUE;

	// console
	while( g_bRun ) {
		if( IsShutdownSignaled() ) { g_bRun = FALSE; break; }

		Sleep( 10 );

		g_agent.Run();

		// 초기화가 준비 되었으면, 리슨 포트를 열고 초기화를 완료한다 
		if( g_bInitReady == TRUE && g_bInitComplete == FALSE ) {

			g_agp.GetListen()->Start();
			g_afp.GetListen()->Start();

			g_bInitComplete = TRUE;

			printf( "Init Completed!\n" );
		}


		if( g_bInitComplete == TRUE ) {

			g_accountDB.Run();
		}

		if( kbhit() ) {

			switch( getch() )
			{
			case '1':
				// 2008년 7월 1일 Ndoors Entertainment 서비스로 이관하면서 인증방식이 변경되어 삭제됨 - by LEEKH 2008.06.28
				//g_gash.AddRequestInfo( REQUESTCODE_AUTH, 1, 1, "test", "test", "111.111.111.111", 0, 0 );
				break;
			
			case '2':
				// 2008년 7월 1일 Ndoors Entertainment 서비스로 이관하면서 인증방식이 변경되어 삭제됨 - by LEEKH 2008.06.28
				//g_gash.AddRequestInfo( REQUESTCODE_AUTH, 1, 1, "gamagpkstst", "gamepottest", "111.111.111.111", 0, 0 );
				break;

			case 27:
				printf("- ESC key pressed...\n");
				g_bRun = FALSE;
				break;
			}
		}

	}
//KHY - 0204 -  중국 PurpleAuth 인증 모듈
//KHY - 0218 - 중국 NHN 피로도 모듈 적용
	CleanupHeadlessSupport( "AuthServer" );
	CloseHandle( g_hMainView );

	// webservice-
	CoUninitialize();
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

void dispInitView()
{
	printf( "-------------------------------------------------------------------------------\n" );
	printf( "AuthServer\n" );
	printf( "-------------------------------------------------------------------------------\n" );

	printf( "- Trying to Connect to ServerAgent..\n" );
}

void dispMainView()
{
	
	COORD coord = { 0, 23 };

	SetConsoleCursorPosition( g_hMainView, coord );

	WriteConsole( g_hMainView, 0, 0, "--------------------------------------------------------------------------------" );
	WriteConsole( g_hMainView, 0, 1, "Auth Server" );
	WriteConsole( g_hMainView, 0, 2, "--------------------------------------------------------------------------------" );

	WriteConsoleAttr( g_hMainView, 0, 0, 80, (8 << 4) | 15 );
	WriteConsoleAttr( g_hMainView, 0, 1, 80, (8 << 4) | 15 );
	WriteConsoleAttr( g_hMainView, 0, 2, 80, (8 << 4) | 15 );

	WriteConsole( g_hMainView, 0, 3, "Compiled and linked - [DATE: %s  TIME: %s ]", __DATE__, __TIME__ );	

	WriteConsole( g_hMainView, 0, 22, " ESC : Quit" );

	dispMainRefresh();
	
}

void dispMainRefresh()
{

}
