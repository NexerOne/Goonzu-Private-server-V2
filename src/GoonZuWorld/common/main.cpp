#include <Mouse.h>
#include <mainfunction.h> 
#include "..\Client\Music\Music.h"
#include "..\MapEdit\MapEdit.h"
#include "Bullet\bullet.h"
#include "Smoke\Smoke.h"

#include "Map\Map.h"
#include "..\Client\Client.h"
#include "..\Server\Server.h"
#include "..\resource.h"
#include "..\Client\Interface\SoundOnOffDlg\SoundOnOffDlg.h"
#include "../Client/NInterface/NSoundOnOffDlg/NSoundOnOffDlg.h"

#include "..\Client\Interface\ServerOnStepNotifyDlg\ServerOnStepNotifyDlg.h"
#include "DevTool\DevCharInfo\DevCharInfo.h"
#include "../Lib/WebHTML/WebHTML.h"
#include "Main.h"
#include "../Client/DLGPositionSave/DLGPositionSave.h"
#include "DBMsg-Person.h"
#include "../Client/MiniHomeUpdates/PopupCheck.h"

#include <crtdbg.h>

#include "NUtil.h"
#include "NFile.h"

// BugTrap includes //////////////////////////////////////////////////////////////
#include <process.h>
#include "Common/CrashHandler.h"
#include <stdio.h>
#include <tchar.h>
#include <eh.h>                 // include set_terminate() declaration

#if !defined(_SERVER) && !defined(_WIN64)
// Include main BugTrap header.
#include "../BugTrap/BugTrap.h"
#endif

#include "NLib/NUpdateTimer.h"//딜레이위한 헤더

#if !defined(_SERVER) && !defined(_WIN64)
// Link with one of BugTrap libraries.
#ifdef _UNICODE
#pragma comment(lib, "BugTrap\\BugTrapU.lib")
#else
#pragma comment(lib, "BugTrap\\BugTrap.lib")
#endif
#endif

#include "NLib/NTech/sdk/nkcore/Include/NkCore.h"
NkCoreInitImplement( NkStaticDataInitor, 0 );

INT_PTR g_iLogHandle = -1;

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

	SI32 siGameMode;
	SI32 siRes, siFull, siContryCode, siRunMode;

	bool bEXCEPTION_ARRAY_BOUNDS_EXCEEDED = true;

	// 덤프 출력 옵션파일을 읽는다.
	FILE* fp = fopen("WriteDump.txt", "r");
	if(fp != NULL)
	{
		char szLine[256] = { '\0' };
		char szName[256] = { '\0' };
		SI32 siVal = 0;
		while( fgets(szLine, 256, fp) != NULL )
		{
			sscanf( szLine, "%s %d", szName, &siVal );
			if( _tcscmp(szLine, "EXCEPTION_ARRAY_BOUNDS_EXCEEDED") == 0 )	bEXCEPTION_ARRAY_BOUNDS_EXCEEDED = (siVal == 1);
		}
		fclose(fp);
	}

	bool bWriteDump = true;
	if( exceptioninfo->ExceptionRecord->ExceptionCode == EXCEPTION_ARRAY_BOUNDS_EXCEEDED &&	bEXCEPTION_ARRAY_BOUNDS_EXCEEDED == false)	bWriteDump = false;

	if( bWriteDump )
	{
		GetGameModeInFile(&siGameMode, &siRes, &siFull, &siContryCode, &siRunMode);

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

#ifdef _CLIENT_MINIDUMP
				if ( true )
#else
				// 서버일경우
				if( siGameMode == GAMEMODE_SERVER )
#endif
				{
					// 저장파일명 셋팅
					SYSTEMTIME st_Time;
					GetLocalTime(&st_Time);

					StringCchPrintf(szDumpFileName, sizeof(szDumpFileName), TEXT("C:\\GoonZuDump\\GoonZu_%04d%02d%02d_%02d%02d%02d.dmp"), 
						st_Time.wYear, st_Time.wMonth, st_Time.wDay, st_Time.wHour, st_Time.wMinute, st_Time.wSecond );

					CreateDirectory("C:\\GoonZuDump",NULL);
				}

				HANDLE hFile = NULL;
				if(_tcslen(szDumpFileName) > 0)
				{
					// 덤프파일 생성
					hFile = ::CreateFile(	szDumpFileName, 
											GENERIC_WRITE, 
											FILE_SHARE_WRITE, 
											NULL, 
											CREATE_ALWAYS,
											FILE_ATTRIBUTE_NORMAL, 
											NULL );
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
	}

	// 배열 인덱스 초과는 정상처리로 돌린다.
	if( exceptioninfo->ExceptionRecord->ExceptionCode == EXCEPTION_ARRAY_BOUNDS_EXCEEDED )
		retval = EXCEPTION_CONTINUE_EXECUTION;

	return retval;
}

#endif
//--------------------------------------------------------------------------------------------------


// BugTrap includes //////////////////////////////////////////////////////////////

SI16 g_siChannelingCode;
char g_nm_id[ 1024 ];
char g_nm_pw[ 1024 ];

// WEB LOGIN SERVICE
char g_szWeb_id[ 1024 ];
char g_szWeb_pw[ 1024 ];
bool g_bWebLoginService;

bool g_bHanAuth;


//[진성] USA 새로운 인증.
bool g_bUSA_Auth;

//KHY - 0204 -  중국 PurpleAuth 인증 모듈

//PCK : IOVATION 인증 모듈
bool	g_bIovationAuth;

DWORD dwQuitTimer;

// 클라이언트 통합 객체. 
cltCommonLogic *pclClient;

// 게임가드 전역 객체

// 활성화 여부 
bool		bActiveSwitch;	
SI32		gsiResolution;				// 게임의 해상도. 
BOOL		g_bFullScreen = TRUE;		// 풀스크린 여부 
SI32		g_siContryCode = 0;			// 국가(언어) 코드
//SI32		g_siRunMode = 0;			// 실행 모드

SI32		g_siServiceAreaCode = 0 ;	// 서비스 코드

// 게임에서 사용되는 변수 
RECT		ScreenRect;					// 지도가 표시되는 영역 

HINSTANCE	g_hInstance;
HINSTANCE	g_hIMEDll = NULL;
HINSTANCE	g_hVersionIMEDll = NULL;

LPDIRECTDRAWSURFACE7 g_lpBackScreen = NULL;	// 게임이 그려질 화면 뒤의 서피스. 
bool		g_bCreate = false;

HANDLE FileMapHandle1;
// USE_NELO
// USE_NELO


BOOL CheckDupGame1(TCHAR *name, TCHAR* title)
{
	FileMapHandle1 = CreateFileMapping((HANDLE)0xffffffff, NULL, PAGE_READWRITE, 0, 1024, name);
	if(FileMapHandle1 != NULL && GetLastError() == ERROR_ALREADY_EXISTS)
	{
		return TRUE;
	}

	return FALSE;
}

void CloseDupGameHandle1()
{
	if(FileMapHandle1)
		CloseHandle(FileMapHandle1);
}

BOOL CheckMultiClient()
{
	SI32	siCheckIndex		= 0;
	char	szUniqueMutex[1024]	= "";
	
	for ( siCheckIndex=0; siCheckIndex<MAX_MULTICLIENT_NUM; siCheckIndex++ )
	{
		// 유니크한 뮤텍스 인덱스 설정후
		ZeroMemory( szUniqueMutex, sizeof(szUniqueMutex) );
		sprintf( szUniqueMutex, "GOONZU_MUTEX_UNIQUE_%02d", siCheckIndex );

		// 무텍스 생성
		HANDLE hUniqueMutex = CreateMutex( NULL, TRUE, szUniqueMutex );

		// 이미 만들어진 것이라면 이것은 기존에 다른 클라가 생성한 것이다
		if ( ::GetLastError() == ERROR_ALREADY_EXISTS )
		{
			CloseHandle( hUniqueMutex );

			// 다음 뮤텍스가 존재하는지 검사하기위해서 여기에서 컨티뉴
			continue;
		}

		break;
	}

	// 검사한 후 
	if ( MAX_MULTICLIENT_NUM <= siCheckIndex )
	{
		return TRUE;
	}

	return FALSE;
	
}

int GetArgument(char* pszString, char* pszOut, SI32 siOutLen)
{
	bool	bQuotation = false;
	SI32	siPtr = 0;
	SI32	siOut = 0;

	if(pszString[siPtr] == '\"' || pszString[siPtr] == '\'')
	{
		bQuotation = true;
		pszOut[siOut++] = pszString[siPtr];
		siPtr++;
	}
	
	while(siOut < siOutLen && pszString[siPtr] != '\0')
	{
		if(pszString[siPtr] == ' ')
		{
			if(bQuotation == false)		break;
			pszOut[siOut++] = pszString[siPtr];
		}
		else if(pszString[siPtr] == '\'' || pszString[siPtr] == '\"')
		{
			pszOut[siOut++] = pszString[siPtr];
			break;
		}
		else
		{
			pszOut[siOut++] = pszString[siPtr];
		}
		siPtr++;
	}

	pszOut[siOut] = '\0';

	//if(bQuotation == true)		siOut += 2;

	return siOut;
}

int MakeArgument( TCHAR* pszString, TCHAR** pszArgc )
{
	bool	bQuotation = false;
	SI32	siPtr = 0;
	SI32	siCount = 0;

	pszArgc[siCount] = pszString;

	if(pszString[siPtr] == '\"' || pszString[siPtr] == '\'')
	{
		bQuotation = true;
		siPtr++;
	}

	while(pszString[siPtr] != '\0')
	{
		if(pszString[siPtr] == ' ')
		{
			if(bQuotation == false)
			{
				siCount++;
				pszString[siPtr] = '\0';
				pszArgc[siCount] = &pszString[siPtr+1];
			}
		}
		else if(pszString[siPtr] == '\'' || pszString[siPtr] == '\"')
		{
			bQuotation = !bQuotation;
		}
		siPtr++;
	}

	return siCount;
}

//--------------------------------------------------------------------------
// Name: WinMain()
// Desc: 윈도우 Main 함수 
//--------------------------------------------------------------------------
int WINAPI WinMain( HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	// -USE_NELO 크래싱 모듈이라서 생성 하면서 바로 핸들을 만든다.
	// -USE_NELO

	//_CrtSetBreakAlloc(6920);

	// 크리티컬 오류 팝업
	size_t	size_Item =		sizeof(cltItem);
	size_t	size_Itemdata	= sizeof(cltItemData);
	if( size_Item != size_Itemdata )
	{
		MessageBox( NULL, "ERROR", "아이템구조체의 크기가 틀립니다.", MB_OK );
	}

	//-------------------------------------------------------------------------------
	// 실행파일에 붙어오는 인자값 처리
	// 배열 0번째 Argument는 항상 실행파일명이도록 처리한다.
	//-------------------------------------------------------------------------------
	TCHAR* pszCmdLine = GetCommandLine();
	SI32 siCmdLineSize = _tcslen(pszCmdLine);
	TCHAR* pszArgs = new TCHAR[siCmdLineSize + 1];	if( pszArgs == NULL )		return -1;
	_tcsncpy(pszArgs, pszCmdLine, siCmdLineSize);	pszArgs[siCmdLineSize] = '\0';

	TCHAR* pszArgv[32];		ZeroMemory(pszArgv, sizeof(pszArgv));
	SI32   siArgc = MakeArgument(pszArgs, pszArgv);

	TCHAR szModuleFileName[MAX_PATH];
	NTCHARStringPath	kModuleFileName;;
	GetModuleFileName( NULL, szModuleFileName, sizeof(szModuleFileName));
	kModuleFileName = "\"";	kModuleFileName += szModuleFileName;	kModuleFileName += "\"";
	if( siArgc <= 0 || pszArgv[0] == NULL )		{		siArgc = 1;		pszArgv[0] = kModuleFileName;	}
	
	TCHAR* pszArg0 = &pszArgv[0][0];
	if( pszArgv[0][0] == '\"' ||  pszArgv[0][0] == '\'' )	{		pszArg0 = &pszArgv[0][1];		}
	if( _tcsncmp( pszArg0, szModuleFileName, sizeof(szModuleFileName) ) != 0 )
	{
		// ARG0이 실행 파일이 아닌 경우
		for( SI32 i=siArgc; i >= 0; i-- )
		{
			pszArgv[i+1] = pszArgv[i];
		}
		siArgc++;
		pszArgv[0] = kModuleFileName;
	}
	//-------------------------------------------------------------------------------


#if defined (USE_MINIDUMP)
	MiniDumper		GoonZuDump;
#endif
#ifdef _SERVER
	InstallCrashHandler( "GameServer" );
#else
	InstallCrashHandler( "GameClient" );
#endif
	//---------------------------------------------------------------------------------
	// 넷마블 id, pw 인자를 넘겨 받는지 검사..
	g_siChannelingCode = 0;

	//---------------------------------------------------------------------------------
	// NHN GameString
	g_bHanAuth	= false;

	//[진성] USA 새로운 인증.
	g_bUSA_Auth		 = false;
	
	//PCK : IOVATION 인증 모듈
	g_bIovationAuth = false;



//KHY - 0204 -  중국 PurpleAuth 인증 모듈


// 일본 서비스

	// 대만 서비스


//KHY - 0204 -  중국 PurpleAuth 인증 모듈


	bool bLaunchMapEdit = false;
	TCHAR szInitialMapFile[MAX_PATH] = {0,};
	for (SI32 argi = 1; argi <= siArgc && argi < 32; ++argi)
	{
		if (!pszArgv[argi]) continue;
		if (_tcsicmp(pszArgv[argi], TEXT("-mapedit")) == 0 || _tcsicmp(pszArgv[argi], TEXT("/mapedit")) == 0 || _tcsicmp(pszArgv[argi], TEXT("mapedit")) == 0)
		{
			bLaunchMapEdit = true;
			if (argi + 1 <= siArgc && argi + 1 < 32 && pszArgv[argi + 1])
			{
				const TCHAR* pArg = pszArgv[argi + 1];
				size_t argLen = _tcslen(pArg);
				if (argLen >= 2 && (pArg[0] == TEXT('"') || pArg[0] == TEXT('\'')))
				{
					StringCchCopyN(szInitialMapFile, MAX_PATH, pArg + 1, argLen - 2);
				}
				else
				{
					StringCchCopy(szInitialMapFile, MAX_PATH, pArg);
				}
			}
			break;
		}
	}

	#ifdef _DEBUG
		_CrtSetDbgFlag( _CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF );
//		_CrtSetBreakAlloc( 25146 );
	#endif

	// 입력 Argument 처리 메모리 해제
	delete[] pszArgs;

	SI32 gamemode	= 0; // 1: Server 2: Client 3: MapEdit
	SI32 runmode	= 0; // 1: Server 2: Client 3: MapEdit

	if(GetGameModeInFile(&gamemode, &gsiResolution, &g_bFullScreen, &g_siContryCode, &runmode ) == false)
	{
		return FALSE ;
	}

	// FullScreen 여부를 얻어온다.
	GetFullScreenInFile( &g_bFullScreen );

	if (bLaunchMapEdit)
	{
		gamemode = GAMEMODE_MAPEDIT;
		g_bFullScreen = FALSE;
	}

	int status=0;
	MSG msg;
	ZeroMemory(&msg, sizeof(msg));

	static int index=0;

	int x, y;

	DWORD windowstyle;

	DWORD dwwidth, dwheight, dwcaptionheight;

	// 디폴트 서비스 지역을 찾는다. 
	SI32 defaultservicearea = 0;
	if(GetDefaultServiceArea(&defaultservicearea) == false)
	{
	}

/*
	// 디폴트 서비스 지역이랑 서비스 코드가 다르면 실행 못한다.
	if ( g_siServiceAreaCode != 0 && g_siServiceAreaCode != defaultservicearea )
		return FALSE ;
*/

	TCHAR NAME[20] = TEXT("") ;
	TCHAR TITLE[64] = TEXT("") ;

	// 한국 HANGAME 서비스 명
	if ( defaultservicearea == ConstServiceArea_Korea )
	{
		MStrCpy(NAME,TEXT("군주 Special"),20);
		MStrCpy(TITLE,TEXT("군주 Special"),20);
	}
	else if ( defaultservicearea == ConstServiceArea_China )
	{
		if( GAMEMODE_CLIENT == gamemode )
		{
			MStrCpy(NAME,TEXT("뻑있엌寮"),20);
			MStrCpy(TITLE,TEXT("뻑있엌寮"),20);
		}
		else
		{
			MStrCpy(NAME,TEXT("GoonzuChina"),20);
			MStrCpy(TITLE,TEXT("GoonzuChina"),20);
		}
	}
	else if ( defaultservicearea == ConstServiceArea_Japan )
	{
		MStrCpy(NAME,TEXT("똍롥"),20);
		MStrCpy(TITLE,TEXT("똍롥"),20);
	}
	else if ( defaultservicearea == ConstServiceArea_English )
	{
		MStrCpy(NAME,TEXT("GoonZu"),20);
		MStrCpy(TITLE,TEXT("GoonZu"),20);
	}
	else if ( defaultservicearea == ConstServiceArea_Taiwan )
	{
		MStrCpy(NAME,TEXT("GoonZu-Taiwan"),20);
		MStrCpy(TITLE,TEXT("GoonZu-Taiwan"),20);
	}
	else if ( defaultservicearea == ConstServiceArea_USA  )
	{
		MStrCpy(NAME,TEXT("Luminary"),20);
		MStrCpy(TITLE,TEXT("Luminary"),20);
	}
	else if ( defaultservicearea == ConstServiceArea_EUROPE )
	{
		MStrCpy(NAME,TEXT("Luminary"),20);
		MStrCpy(TITLE,TEXT("Luminary"),20);
	}
	else if ( defaultservicearea == ConstServiceArea_NHNChina )
	{
		MStrCpy(NAME,TEXT("뻑있엌寮"),20);
		MStrCpy(TITLE,TEXT("뻑있엌寮"),20);
	}

	//------------------------------------------------------------
	// 윈도우 만들기 
	//------------------------------------------------------------
	if (gamemode == GAMEMODE_MAPEDIT)
	{
		MStrCpy(TITLE, TEXT("Luminary Map Editor"), 64);
	}

	HWND hwnd;
	WNDCLASS wc;

	wc.style=/*CS_HREDRAW|CS_VREDRAW|*/CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS;
	wc.lpfnWndProc=WindowProc;
	wc.cbClsExtra=0;
	wc.cbWndExtra=0;
	wc.hInstance=hInstance;
	wc.hIcon=LoadIcon( hInstance, MAKEINTRESOURCE(IDI_ICON_GOONZU));
	wc.hCursor=LoadCursor(hInstance, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
	wc.lpszMenuName=NAME;
	wc.lpszClassName=NAME;
	RegisterClass(&wc);
	
	g_hInstance = hInstance;

	if( g_bFullScreen )
	{	
		windowstyle = WS_POPUP;
		x = 0;
		y = 0;

		dwwidth = (DWORD)CW_USEDEFAULT;
		dwheight = (DWORD)CW_USEDEFAULT;

		dwcaptionheight = 0;

	}
	else
	{
		windowstyle = WS_OVERLAPPED | WS_SYSMENU | WS_CAPTION | WS_MINIMIZEBOX;
		x = 0;
		y = 0;

		dwwidth = 800;
		dwheight = 600;
		
		// 비스타 인지 체크 해서 창 사이즈를 가로, 세로 3픽셀식 줄여준다. 
		// 여의치 않다면 서페이스를 늘려주는 방안을 검토해 볼참. [영진]
		
		
		
		OSVERSIONINFOEX osvi;
		//BOOL bOsVersionInfoEx;

		ZeroMemory( &osvi , sizeof(OSVERSIONINFOEX) );
		osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEX);
		
		// 성공적으로 운영체제 정보를 읽어왔다면
		bool bOsVersinInfoGet = false;
		bool bIsVista = false;

		// Ex 함수로 못읽어 오면 걍 함수로 읽어온다
		if( GetVersionEx((OSVERSIONINFO*)&osvi) )
		{
			bOsVersinInfoGet = true;			
		}
		else
		{
			osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
			if( GetVersionEx((OSVERSIONINFO*)&osvi) )
			{
				bOsVersinInfoGet = true;			
			}
			else
			{
				bOsVersinInfoGet = false;			
			}
		}

		// OS 정보를 성공적으로 읽어온 경우 비스타인지 판별한다
		if(bOsVersinInfoGet == true)
		{
			if( osvi.dwPlatformId == VER_PLATFORM_WIN32_NT )
			{
				// 비스타인가?
				if( osvi.dwMajorVersion == 6 && osvi.dwMinorVersion == 0 && osvi.wProductType == VER_NT_WORKSTATION )
				{
                    bIsVista = true;

					dwwidth = 797;
					dwheight = 597;
				}
				// 윈도우 7
				else if( osvi.dwMajorVersion == 6 && osvi.dwMinorVersion == 1 && osvi.wProductType == VER_NT_WORKSTATION )
				{
					dwwidth = 797;
					dwheight = 597;
				}
			}
		}



		/*
		dwwidth			= GetSystemMetrics(SM_CXSIZEFRAME);
		dwheight		= GetSystemMetrics(SM_CYSIZEFRAME);
		*/

		dwcaptionheight	= GetSystemMetrics(SM_CYCAPTION);
	}
	
	hwnd=CreateWindowEx
		(
		//WS_EX_OVERLAPPEDWINDOW,
        WS_EX_APPWINDOW,
        NAME,
        TITLE,
        windowstyle,
		x, y,
		dwwidth,
		dwheight,
		NULL, 
		NULL,
		hInstance,
		NULL);

	if(hwnd==NULL)
		return FALSE;

	HANDLE	hMutex = NULL;

#ifndef _DEBUG

		// 중복된 게임이 있는지 확인한다. 
		if( gamemode != GAMEMODE_MAPEDIT && (_taccess( TEXT("Config/master.dat"), 0 )) == -1)
		{
			if( CheckDupGame1(NAME, TITLE) == TRUE )
			{
				SetForegroundWindow( FindWindowEx( NULL, NULL, NAME, TITLE ) );
				CloseDupGameHandle1();

				return FALSE;
			}
		}
	

#endif

	if( g_bFullScreen )
	{
		ShowWindow( hwnd, nCmdShow );
		UpdateWindow(hwnd);
	}

	g_hIMEDll = LoadLibrary( TEXT("imm32.dll") );
	g_hVersionIMEDll = LoadLibrary( TEXT("version.dll") );


	//-----------------------------------------
	// 해상도를 결정한다. 
	//-----------------------------------------
	//-------------------------------------
	// 윈도우 해상도 체크
	//-------------------------------------
	// KHY - 1218 - 1024x600 해상도 추가. imsi

	if(g_SoundOnOffDlg.m_bBigDisplayMode == 1) // 디폴트가 true 이기 때문에  항상 1024x768 이 기본이다.
	{
		gsiResolution	= 2; // 1024x768
		
	//	if (gamemode== GAMEMODE_MAPEDIT )
	//	{
	//		gsiResolution = 3 ;
	//	}
	}
	else
	{
		gsiResolution	= 1; // 800x600 - 들어갈 일이 없다.
	}

	//게임모드가 서버가 아닐때 해상도 체크.
	if( gamemode != 1) 
	{
		
			RECT rc;
			::GetWindowRect(GetDesktopWindow(), &rc);

			//if( (rc.right - rc.left < 1024) || (rc.bottom - rc.top < 768) )
			if( (rc.right - rc.left < 1024) || (rc.bottom - rc.top < 600) )
			{
				TCHAR* pTitle = GetTxtFromMgr(836);
				TCHAR* pText = GetTxtFromMgr(7103);

				MsgBox(pTitle, pText);
				SAFE_DELETE(pclClient);
				
				// 프로그램 종료
				return FALSE;
			}
		

			else if (rc.bottom - rc.top == 600)
			{
				gsiResolution	= 4; // 1024x600		
			}

	}

	//----------------------------------------

	//-----------------------------------------
	// 다이얼로그 위치 파일을 불러온다. 
	//-----------------------------------------
	g_DlgPositionSave.LoadPosition();

	// 클라이언트 객체를 만든다.
	if(gamemode == 1)
	{
		ShowWindow(hwnd, (nCmdShow == SW_HIDE) ? SW_HIDE : SW_SHOWNORMAL );
		UpdateWindow(hwnd);

//----------------------------------------------------------------
// 서버만 컴파일 됨
//----------------------------------------------------------------
#ifdef _SERVER
//----------------------------------------------------------------

		pclClient = NkNew cltServer( NAME, hwnd, hInstance, GAMEMODE_SERVER, defaultservicearea, runmode );

#else

		MessageBox(NULL, TEXT("can't execute mode"), TEXT("exe"), MB_OK|MB_TOPMOST);
		return FALSE;

//----------------------------------------------------------------
// 서버만 컴파일 됨
//----------------------------------------------------------------
#endif //_SERVER
//----------------------------------------------------------------
	}
	else
	{
		/*
		if ( CreateDirectDraw( hwnd, g_SoundOnOffDlg.m_bBigDisplayMode?MODE_GRAPHICS1024_768:MODE_GRAPHICS800_600 ) == FALSE )
		{
			MessageBox( NULL, TEXT("DDraw Init Fail"), TEXT("Error"), MB_OK );
		}
		*/

		if(gamemode == 2)
		{
			//g_ServerOnStepNotifyDlg.Create( hInstance, hwnd, GAMEMODE_CLIENT ,g_SoundOnOffDlg.m_bBigDisplayMode?MODE_GRAPHICS1024_768:MODE_GRAPHICS800_600 , defaultservicearea );

			// KHY - 1218 - 1024x600 해상도 추가. imsi
			SI16 ScreenMode = 0;

			switch(gsiResolution)
			{
				case 2:
					ScreenMode = MODE_GRAPHICS1024_768;
					break;
				case 4:
					ScreenMode = MODE_GRAPHICS1024_600;
					break;
				case 1:
					ScreenMode = MODE_GRAPHICS800_600;
					break;
				default:
					break;
			}

			g_ServerOnStepNotifyDlg.Create( hInstance, hwnd, GAMEMODE_CLIENT ,ScreenMode , defaultservicearea );

		//KHY - 0204 -  중국 PurpleAuth 인증 모듈
				pclClient = NkNew cltClient( NAME, hwnd, hInstance, GAMEMODE_CLIENT, defaultservicearea, NULL, runmode);

			cltClient* pclclient = (cltClient*)pclClient;


			// 게임가드 초기화 및 결과 처리


			//cltClient* pclclient = (cltClient*)pclClient;
			pclclient = (cltClient*)pclClient;
			if(pclclient)
			{
				if(pclClient->siServiceArea == ConstServiceArea_NHNChina)
				{
					pclclient->HanAuth_Lib_HanReportSendPosLog_Client_NHNCHINA(pclclient->clSelectedWorldInfo.baseinfo.siServerID ,pclclient->m_szPorteAuth_UserID, HANREPORT_CLIENT_GAMESTART);
				}
				else
				{
					pclclient->HanAuth_Lib_HanReportSendPosLog_Client(pclclient->m_szHanAuth_UserID, HANREPORT_CLIENT_GAMESTART);

				}

			}

#ifndef _DEBUG
			// Serverinfo 폴더, 파일 삭제
			/*DeleteFile(TEXT("Serverinfo/Serverinfo.txt"));
			DeleteFile(TEXT("Serverinfo/Serverinfo.txt"));
			RemoveDirectory(TEXT("Serverinfo"));*/
#endif

			DeleteFile(TEXT("Config.ErrorLog.log"));
		}
		else 
		{
			ShowWindow(hwnd, SW_SHOW);
			UpdateWindow(hwnd);

			pclClient = NkNew cltMapEdit( NAME, hwnd, hInstance, GAMEMODE_MAPEDIT, defaultservicearea, runmode );
		}

	}

	if(pclClient)
	{
		// 비스타 인지 체크 해서 창 사이즈를 가로, 세로 3픽셀식 줄여준다. 
		// 여의치 않다면 서페이스를 늘려주는 방안을 검토해 볼참. [영진]

		OSVERSIONINFOEX osvi;
		//BOOL bOsVersionInfoEx;

		ZeroMemory( &osvi , sizeof(OSVERSIONINFOEX) );
		osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEX);

		// 성공적으로 운영체제 정보를 읽어왔다면
		bool bOsVersinInfoGet = false;

		// Ex 함수로 못읽어 오면 걍 함수로 읽어온다
		if( GetVersionEx((OSVERSIONINFO*)&osvi) )
		{
			bOsVersinInfoGet = true;			
		}
		else
		{
			osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
			if( GetVersionEx((OSVERSIONINFO*)&osvi) )
			{
				bOsVersinInfoGet = true;			
			}
			else
			{
				bOsVersinInfoGet = false;			
			}
		}

		// OS 정보를 성공적으로 읽어온 경우 비스타인지 판별한다
		if(bOsVersinInfoGet == true)
		{
			
			pclClient->dwPlatformId = osvi.dwPlatformId;
			pclClient->dwMajorVersion = osvi.dwMajorVersion;
			pclClient->dwMinorVersion = osvi.dwMinorVersion;
			pclClient->wProductType = osvi.wProductType;
		}

		pclClient->Create();
		pclClient->MainInit();
		if(gamemode == GAMEMODE_MAPEDIT)
		{
			if (szInitialMapFile[0] == 0 || ((cltMapEdit*)pclClient)->LoadMapFromPath(szInitialMapFile) == FALSE)
				_tcscpy(((cltMapEdit*)pclClient)->MapFileShortName, TEXT("MainMap.map"));
		}
	}
	else
	{
		MessageBox(NULL, TEXT("ds9f37jf"), TEXT("fd927jff"), MB_OK|MB_TOPMOST);
	}

// 윈도우 해상도 체크를 먼저한다.	
/*	
	//-------------------------------------
	// 윈도우 해상도 체크
	//-------------------------------------
	RECT rc;
	::GetWindowRect(GetDesktopWindow(), &rc);

	// KHY - 1218 - 1024x600 해상도 추가. imsi
	//if( (rc.right - rc.left < 1024) || (rc.bottom - rc.top < 768) )
	if( (rc.right - rc.left < 1024) || (rc.bottom - rc.top < 600) )
	{
		TCHAR* pTitle = GetTxtFromMgr(836);
		TCHAR* pText = GetTxtFromMgr(7103);

		MsgBox(pTitle, pText);
#ifdef USE_GAME_GUARD_CLIENT
		SAFE_DELETE(pNpgl);
#endif
		SAFE_DELETE(pclClient);
		
		// 프로그램 종료
		return FALSE;
	}
*/
	HACCEL haccel;      // handle to accelerator table 
	haccel = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDR_ACCELERATOR)); 


	//게임가드에 게임 클라이언트의 메인 윈도우 핸들 전달





	// Config 폴더 생성
	CreateDirectory("Config", NULL);

	HANDLE hServerStopEvent = NULL;
	if (gamemode == 1)
	{
		char szEvtName[64];
		sprintf(szEvtName, "Local\\GoonZuShutdown_%lu", GetCurrentProcessId());
		hServerStopEvent = CreateEventA(NULL, TRUE, FALSE, szEvtName);
	}

	int i;
	bool loop = true;
	while( loop )
    {

		for( i = 0; i < 10; ++i ) { 

			if (PeekMessage( &msg, NULL, 0, 0, PM_NOREMOVE))
			{
				if (!GetMessage( &msg, NULL, 0, 0))
				{ 
					return msg.wParam;
				}

				
				SI32 siTranslated = 0;
				// login 후에나 Translate 되도록 한다.
				if(pclClient && pclClient->GetFrame()>0 
				  && pclClient->GetGameStatus() == GS_GAME )
				{
					siTranslated = TranslateAccelerator(hwnd, haccel,&msg);
				}
				
				if(!siTranslated)
				{
					if(pclClient == NULL || pclClient->ModalessDlgProc(&msg) == FALSE )
					{
						TranslateMessage(&msg); 
						DispatchMessage(&msg);
					}
				}
				
			}
			else
			{
				if(gamemode == 1) Sleep(10);
				break;
			}
		}
		
		// 종료자가설정되어 있다면 종료한다. 
		if(dwQuitTimer)
		{
			bool bquitswitch = false;
			if(pclClient)
			{
				if((pclClient->CurrentClock - dwQuitTimer) > 2000)
				{
					dwQuitTimer = 0;

//					cltMsg clMsg(GAMEMSG_REQUEST_HOPETOQUIT, 0, NULL);
//					pclClient->SendMsgToServer((sPacketHeader*)&clMsg);

					bquitswitch = true;
				}

			}
			else
			{
				bquitswitch = true;
			}

			if(bquitswitch)
			{
				// -USE_NELO

				DestroyWindow(hwnd);
			}
		}


		if(pclClient)
		{
			pclClient->CurrentClock	= timeGetTime();
			
			// 네트워크 게임 메시지를 처리한다. 
			pclClient->NetworkOperation();

			pclClient->ClientWinMain();
		}

		if (hServerStopEvent && WaitForSingleObject(hServerStopEvent, 0) == WAIT_OBJECT_0)
		{
			DestroyWindow(hwnd);
			break;
		}

	}
	if (hServerStopEvent)
	{
		CloseHandle(hServerStopEvent);
		hServerStopEvent = NULL;
	}

	if ( g_hIMEDll )
	{
		FreeLibrary( g_hIMEDll );
		g_hIMEDll = NULL;
	}

	if ( g_hVersionIMEDll )
	{
		FreeLibrary( g_hVersionIMEDll );
		g_hVersionIMEDll = NULL;
	}



	if(hMutex)
	{
		CloseHandle(hMutex);
		hMutex = NULL;
	}


	return msg.wParam;
}


bool GetDefaultServiceArea(SI32* pservicearea)//, SI32* psiAge /* = NULL */ )
{
	FILE* fp;
	TCHAR buffer[1024];
	TCHAR szservicearea[128];

	fp = _tfopen( TEXT("ServiceArea.txt"), TEXT("rt") );
	if(fp == NULL)
	{
		MsgBox( TEXT(" No <ServiceArea.txt> file"), TEXT("Error") );
		return false;
	}

	_fgetts(buffer, 1024, fp);
	_stscanf(buffer, TEXT("%s"), 	szservicearea);

	fclose(fp);



	*pservicearea = GetServiceAreaFromCode(szservicearea);

	//if( (*pservicearea != ConstServiceArea_Korea) )
	//{
		g_SoundOnOffDlg.m_bFullScreenMode = true;
		g_SoundOnOffDlg.m_bTmpFullScreenMode = true;

		if( g_bFullScreen )
		{
			g_SoundOnOffDlg.m_bMaxWindowMode = true;
			g_SoundOnOffDlg.m_bTmpMaxWindowMode = true;

			if( g_SoundOnOffDlg.m_bFullScreenMode == false )
			{
				g_SoundOnOffDlg.m_bFullScreenMode = true;
				g_SoundOnOffDlg.m_bTmpFullScreenMode = true;
			}
		}
		else
		{
			g_SoundOnOffDlg.m_bMaxWindowMode = false;
			g_SoundOnOffDlg.m_bTmpMaxWindowMode = false;
		}
	//}

	return true;
}

// 서비스 지역 코드를 근거로 서비스지역 정보를 얻는다. 
SI32 GetServiceAreaFromCode(TCHAR* sztext)
{
	if(_tcscmp(sztext, TEXT("SERVICEAREA_KOREA")) == 0)
	{
		return ConstServiceArea_Korea;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_CHINA")) == 0)
	{
		return ConstServiceArea_China;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_TAIWAN")) == 0)
	{
		return ConstServiceArea_Taiwan;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_JAPAN")) == 0)
	{
		return ConstServiceArea_Japan;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_ENGLISH")) == 0)
	{
		return ConstServiceArea_English;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_USA")) == 0)
	{
		return ConstServiceArea_USA ;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_NHNCHINA")) == 0)
	{
		return ConstServiceArea_NHNChina;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_EUROPE")) == 0)
	{
		return ConstServiceArea_EUROPE;
	}
	else 	if(_tcscmp(sztext, TEXT("SERVICEAREA_DEV")) == 0)
	{
		return ConstServiceArea_DEV;
	}
	
	else
	{
		MsgBox(TEXT("vc38fj"), TEXT("fd3:%s"), sztext);
	}

	return 0;
}

// 파일에서 GameMode를 얻어온다. 
bool GetGameModeInFile( SI32* pgamemode, SI32* pres, BOOL* bFullScreen, SI32* siContryCode, SI32* siRunMode )
{
	FILE* fp = NULL;
	TCHAR buffer[1024];

	SI32 gamemode = 0;
	SI32 resolution = 0;
	SI32 bfull = 0;
	SI32 contry = 0;
	SI32 runmode = 0;

	SI16 siSuccess = 0;

	NFile file; 

	file.LoadFile( TEXT("GameMode.dat") );

	NCryptHeader *pHeader = (NCryptHeader *)file.GetBuffer();
	if( pHeader->id[ 0 ] == 'N' &&
		pHeader->id[ 1 ] == 'C' &&
		pHeader->id[ 2 ] == 'R' ) 
	{

		// dwDataSize comes from the file and used to be used as a raw index
		// into buffer[1024*100] with no bound check, so a malformed file
		// wrote out of bounds (a stack overflow in the 102400-TCHAR buffers).
		if( NLoadCryptFile( TEXT("GameMode.dat"),  (BYTE*)buffer ) == false )
		{
			pHeader = NULL;
		}
		else if( pHeader->dwDataSize < sizeof( buffer ) )
		{
			buffer[ pHeader->dwDataSize ] = NULL;
		}
		else
		{
			buffer[ ( sizeof( buffer ) / sizeof( TCHAR ) ) - 1 ] = NULL;
		}


	} else {

		fp = _tfopen( TEXT("GameMode.dat"), TEXT("rt") );
		if(fp == NULL)
		{
			MsgBox(TEXT(" No <GameMode.dat> file"), TEXT("Error"));
			return false;
		}

		_fgetts(buffer, 1024, fp);
	}

	siSuccess = _stscanf( buffer, TEXT("%d %d %d %d %d"), 	&gamemode, &resolution, &bfull, &contry, &runmode );

	if( fp )fclose(fp);

	if(siSuccess == 4)
	{
		runmode = RUNMODE_REAL;
	}
	else if(siSuccess == 3)
	{
		contry = 0;
		runmode = RUNMODE_REAL;
	}
	else if(siSuccess == 2)
	{
		bfull = 0;
		contry = 0;
		runmode = RUNMODE_REAL;
	}
	else if(siSuccess == 1 )
	{
        resolution = 1;        
		bfull = 0;
		contry = 0;
		runmode = RUNMODE_REAL;
	}
	else if(siSuccess < 1 )
	{
		gamemode = GAMEMODE_CLIENT;	// Default GameMode!!
        resolution = 1;        
		bfull = 0;
		contry = 0;
		runmode = RUNMODE_REAL;
	}

	*pgamemode		= gamemode;
	*pres			= resolution;
	*bFullScreen	= bfull;
	*siContryCode	= contry;
	*siRunMode		= runmode;

	return true;
}

bool SetGameModeInFile(SI32 gamemode, SI32 res, BOOL bFullScreen, SI32 runmode )
{
	if(gamemode != GAMEMODE_CLIENT && gamemode != GAMEMODE_SERVER && gamemode != GAMEMODE_MAPEDIT)
		return false;
	if( res != 0 && res != 1 && res != 2)
		return false;

	char buffer[ 4096 ];

	/*
	FILE* fp;

	fp = _tfopen(TEXT("GameMode.txt"), TEXT("wt"));

	if( fp == NULL )
	{
		MsgBox(TEXT(" Fail to Create <GameMode.txt> file"), TEXT("Error"));
		return false;
	}
	
	if( bFullScreen == TRUE )
		_ftprintf( fp, TEXT("%d %d %d"), gamemode, res, 1 );
	else
		_ftprintf( fp, TEXT("%d %d %d"), gamemode, res, 0 );

	fclose( fp );
	*/

	buffer[ 0 ] = NULL;

	if( bFullScreen == TRUE )
		sprintf( buffer, TEXT("%d %d %d %d %d"), gamemode, res, 1, 0, runmode );
	else
		sprintf( buffer, TEXT("%d %d %d %d %d"), gamemode, res, 0, 0, runmode );

	
	int len = strlen( buffer );

	if( len > 0 ) NWriteCryptFile( TEXT("GameMode.dat"), (BYTE*)buffer, len );

	return true;
}


SI32 GetGameVersionInFile()
{
	FILE* fp = NULL;
	TCHAR buffer[1024];

	SI32 gameversion = 0;
	SI16 siSuccess = 0;

	NFile file; 

	if(file.LoadFile( TEXT("Version.dat") ) == false)
	{
		return gameversion;
	}

	NCryptHeader *pHeader = (NCryptHeader *)file.GetBuffer();
	if( pHeader->id[ 0 ] == 'N' &&
		pHeader->id[ 1 ] == 'C' &&
		pHeader->id[ 2 ] == 'R' ) 
	{

		// dwDataSize comes from the file and used to be used as a raw index
		// into buffer[1024*100] with no bound check, so a malformed file
		// wrote out of bounds (a stack overflow in the 102400-TCHAR buffers).
		if( NLoadCryptFile( TEXT("Version.dat"),  (BYTE*)buffer ) == false )
		{
			pHeader = NULL;
		}
		else if( pHeader->dwDataSize < sizeof( buffer ) )
		{
			buffer[ pHeader->dwDataSize ] = NULL;
		}
		else
		{
			buffer[ ( sizeof( buffer ) / sizeof( TCHAR ) ) - 1 ] = NULL;
		}


	} else {

		fp = _tfopen( TEXT("Version.dat"), TEXT("rt") );
		if(fp == NULL)
		{
			MsgBox(TEXT(" No <Version.dat> file"), TEXT("Error"));
			return false;
		}

		_fgetts(buffer, 1024, fp);
	}

	siSuccess = _stscanf(buffer, TEXT("%d"), &gameversion );
	if( fp )fclose(fp);

	if(siSuccess == 1)
	{
		
	}
	else
	{
		gameversion = 0;
	}

	return gameversion;
}

bool SetGameVersionInFile(SI32 siVersion)
{
	if(siVersion <= 0)
		return false;

	char buffer[ 4096 ];
	buffer[ 0 ] = NULL;

	sprintf( buffer, TEXT("%d"), siVersion );
	int len = strlen( buffer );

	if( len > 0 ) NWriteCryptFile( TEXT("Version.dat"), (BYTE*)buffer, len );

	return true;
}

// 파일에서 FullScreen 여부를 얻어온다. 
bool GetFullScreenInFile( BOOL* bFullScreen )
{
	FILE* fp;
	TCHAR buffer[1024];

	//*bFullScreen = 0;	// 창모드를 디폴트로
	SI32 bfull = 0;

	SI16 siSuccess = 0;

	fp = _tfopen(TEXT("FullScreen.txt"), TEXT("rt"));
	if(fp == NULL)
	{
#if defined(_DEBUG)
//		MsgBox(TEXT(" No <FullScreen.txt> file"), TEXT("Error"));
#endif
		return false;
	}

	_fgetts(buffer, 1024, fp);

	siSuccess = _stscanf(buffer, TEXT("%d"), 	&bfull );

	fclose(fp);

	if(siSuccess != 1 )
	{
		bfull = 0;
	}

	*bFullScreen	= bfull;

	return true;
}

bool SetFullScreenInFile( BOOL bFullScreen )
{
	if( bFullScreen < 0 )
		return false;

	FILE* fp;

	fp = _tfopen(TEXT("FullScreen.txt"), TEXT("wt"));

	if( fp == NULL )
	{
#if defined(_DEBUG)
//		MsgBox(TEXT(" Fail to Create <FullScreen.txt> file"), TEXT("Error"));
#endif
		return false;
	}
	
	if( bFullScreen == TRUE )
		_ftprintf( fp, TEXT("%d"), 1 );
	else
		_ftprintf( fp, TEXT("%d"), 0 );

	fclose( fp );

	return true;
}

void GetServerNameFromServerUnique(SI32 ServerUnique, TCHAR* szServername)
{

	switch(ServerUnique)
	{
	case 0:  sprintf(szServername,"%s","테스트"); break;
	case 1:  sprintf(szServername,"%s","global"); break;
	default: 
			 {
				 sprintf(szServername,"%s","없음"); break;
				 //MsgBox("fhjskhfjd", "servername:%s", szServername);			
			 }		
	}	

}
