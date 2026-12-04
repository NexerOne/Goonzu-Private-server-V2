#include "commonlogic.h"

#include "HelpMgr.h"

extern cltCommonLogic* pclClient;

#define Free(p)		free(p); p = NULL;

cltHelpMgr g_pHelpMgr;
cltHelpMgr g_pHelpStructureMgr;

cltHelpMgr::cltHelpMgr()
{
	for ( int i = 0 ; i < MAX_HelpMgr_NUM ; i ++ )
		m_szText[i] = NULL ;

	MStrCpy(m_szNULL,TEXT("NULL"),8);
}

cltHelpMgr::~cltHelpMgr()
{
	for ( int i = 0 ; i < MAX_HelpMgr_NUM ; i ++ )
	{
		if ( m_szText[i] != NULL )
		{
			Free(m_szText[i]);
		}
	}
}

void cltHelpMgr::Create(TCHAR * szFileName)
{
	if ( !OpenFile(szFileName) )
		MsgBox(TEXT("error"),TEXT("can't open %s file!!"),szFileName);
}

BOOL cltHelpMgr::OpenFile(TCHAR * szFileName)
{

	return FALSE;
}

TCHAR * cltHelpMgr::GetHelpMgr(SI32 Unique)
{
	if ( Unique <= 0 || Unique > MAX_HelpMgr_NUM ) return NULL ;
	return m_szText[Unique-1];
}

// 텍스트 매니저에서 텍스트를 얻어온다.
TCHAR * GetHelpFromMgr(SI32 index , bool bStructure )
{
	TCHAR * buffer = NULL ;

	if ( bStructure )
	{
		buffer = g_pHelpStructureMgr.GetHelpMgr(index);
		if ( !buffer )
		{
#ifdef _DEBUG
			MsgBox(TEXT("NoStructureMsg"),TEXT("%d"),index);
#endif
			return g_pHelpStructureMgr.m_szNULL;
		}
	}
	else
	{
		buffer = g_pHelpMgr.GetHelpMgr(index);
		if ( !buffer )
		{
#ifdef _DEBUG
			MsgBox(TEXT("NoTextMsg"),TEXT("%d"),index);
#endif
			return g_pHelpMgr.m_szNULL;
		}
	}

	return buffer ;
}

// the Free() helper above is a local convenience; do not let it escape
// this translation unit and collide with class methods named Free().
#undef Free
