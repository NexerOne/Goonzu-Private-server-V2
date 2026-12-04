#include "../Client/AutoMacroMgr/clAutoMacroManager.h"
#include "TlHelp32.h"
//#include "Psapi.h"
//#pragma comment(lib, "psapi.lib")


CAutoMacroManager::CAutoMacroManager(void)
{
	ZeroMemory(this, sizeof(CAutoMacroManager));

	NEW_PROCESS_NAME(m_pszProcessName[0], "OK군주SPlus.exe");	
}

CAutoMacroManager::~CAutoMacroManager(void)
{
	for(SI32 i = 0; i < MAX_PROCESS_NAME_COUNT; ++i)
	{
		SAFE_DELETE_ARRAY(m_pszProcessName[i])
	}
}

void CAutoMacroManager::Init(void)
{
	
}

void CAutoMacroManager::ShutDown(void)
{
	for(SI32 i = 0; i < MAX_PROCESS_NAME_COUNT; ++i)
	{
		SAFE_DELETE_ARRAY(m_pszProcessName[i])
	}

	// 클라이언트 종료.
	exit(1);
}


bool CAutoMacroManager::IsCheckMacro(void)
{
	// 호환성을 위해 이부분 변경

	/////////////////////////////////////////////////

	HANDLE	hSnap = CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
	if ( INVALID_HANDLE_VALUE == hSnap )
	{
		return false;
	}

	PROCESSENTRY32	peEntry;	// 모듈정보를 받아올 구조체
	peEntry.dwSize = sizeof(PROCESSENTRY32);

	BOOL			bContinue = false;

	for ( SI32 siCount=0; siCount<MAX_PROCESS_NAME_COUNT; siCount++ )
	{
		if( NULL == m_pszProcessName[siCount] )
		{
			break;
		}

		bContinue = Process32First( hSnap, &peEntry );

		while ( bContinue )
		{
			// 인수의 모듈이름과 같은지
			if ( _tcscmp(peEntry.szExeFile, m_pszProcessName[siCount]) == 0 )
			{
				CloseHandle( hSnap );
				return true;
			}

			bContinue = Process32Next( hSnap, &peEntry );
		}
	}

	CloseHandle( hSnap );

	return false;

}


bool CAutoMacroManager::Undate(void)
{
	// 오토프로그램을 사용한다면 처리.
	if(true == IsCheckMacro())
	{
		return true;	
	}
	
	return false;
}
