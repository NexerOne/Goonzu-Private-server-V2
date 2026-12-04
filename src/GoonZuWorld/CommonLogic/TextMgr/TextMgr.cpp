#include "../../CommonLogic/CommonLogic.h"

#include "TextMgr.h"
#include "NLib/NTextManager.h"

extern cltCommonLogic* pclClient;

#define Free(p)		free(p); p = NULL;

//cltTextMgr g_pTextMgr;
//cltTextMgr g_pStructureMgr;
NTextManager g_pTextManager;
NTextManager g_pItemTextManager;
NTextManager g_pQuestTextManager;

TCHAR tokens[ MAX_TOKEN ][ MAX_STRING_LENGTH ];

/*
void cltTextMgr::Create(TCHAR * szFileName)
{
	if ( !OpenFile(szFileName) )
		MsgBox(TEXT("error"),TEXT("can't open %s file!!"),szFileName);
}
*/

/*	return FALSE;

}
*/

/*
TCHAR * cltTextMgr::GetTextMgr(SI32 Unique)
{
	if ( Unique <= 0 || Unique > MAX_TEXTMGR_NUM ) return NULL ;
	return m_szText[Unique-1];
}
*/

// 텍스트 매니저에서 텍스트를 얻어온다
TCHAR * GetTxtFromMgr(SI32 index , bool bStructure )
{
	TCHAR * buffer = NULL ;
	TCHAR strIndex[MAX_TEXT_KEY] = TEXT("");
//	TCHAR szNULL[8] = TEXT("");

	if ( bStructure )
	{
		StringCchPrintf(strIndex, MAX_TEXT_KEY, TEXT("%d"), index+15000);//15000번대 이상의 텍스트는 인덱스+15000

		buffer = g_pTextManager.GetText(strIndex);
		if (!buffer)
		{
			MsgBox(TEXT("NoStructureMsg"),TEXT("%d"),index);

//			MStrCpy(szNULL,TEXT("NULL"),8);
			return TEXT("NULL");
		}

	}
	else
	{
		StringCchPrintf(strIndex, MAX_TEXT_KEY, TEXT("%d"), index);

		buffer = g_pTextManager.GetText(strIndex);
		if (!buffer)
		{
			MsgBox(TEXT("Text Manager NoTextMsg"),TEXT("%s"),strIndex);

//			MStrCpy(szNULL,TEXT("NULL"),8);
			return TEXT("NULL");
		}

	}
	    
	return buffer ;
}

// 아이템 텍스트 매니저에서 텍스트를 얻어온다.
TCHAR * GetItemTxtFromMgr( SI32 index  )
{
	static char szNULL[8] = TEXT("NULL");

	char * buffer = NULL ;
	NTCHARString64 kIndex;

	kIndex = SI32ToString( index );

	buffer = g_pItemTextManager.GetText( kIndex );
	if (!buffer)
	{
		MsgBox( TEXT("NoItemTextMsg"), TEXT("%s"), (TCHAR*)kIndex );
		return szNULL;
	}

	return buffer ;
}

TCHAR * GetQuestTxtFromMgr( TCHAR* pszUnique )
{
	static TCHAR szNULL[8] = TEXT("NULL");

	if ( NULL == pszUnique )
	{
		return szNULL;
	}

	TCHAR* pszBuffer = g_pQuestTextManager.GetText( pszUnique );
	if ( NULL == pszBuffer )
	{
		MsgBox( TEXT("Quest NoTextMsg"), TEXT("%s"), pszUnique );
		return szNULL;
	}

	return pszBuffer;

}

// 텍스트 매니저에서 텍스트를 얻어온다.
TCHAR * GetHelpFromMgr(SI32 index)
{
	TCHAR * buffer = NULL ;
	TCHAR strIndex[MAX_TEXT_KEY] = TEXT("");
//	TCHAR szNULL[8] = TEXT("");

	StringCchPrintf(strIndex, MAX_TEXT_KEY, TEXT("%d"), index+20000);

	buffer = g_pTextManager.GetText(strIndex);
	if (!buffer)
	{
		MsgBox(TEXT("Help NoTextMsg"),TEXT("%s"),strIndex);

//		MStrCpy(szNULL,TEXT("NULL"),8);
//		return szNULL;
		return TEXT("NULL");
	}

	return buffer ;
}


void ParseText( TCHAR *str )
{
	int i;
	int startpos = 0;

	int token_index = 0;
	int token_len = 0;
	
	int first_space = 0; 
	BOOL bSpace = FALSE;

	int len = _tcslen( str );

	for( i = 0; i < MAX_TOKEN; ++i ) {

		tokens[ i ][ 0 ] = NULL; 
	}


	for( int i = 0; i <= len; ++i ) 
	{
		if( str[ i ] == ' ' )
		{
			if( bSpace == FALSE )
			{
				first_space = i;
				bSpace = TRUE;
			}
			continue;
		}

		if( str[ i ] == '\t' || str[ i ] == 10 || str[ i ] == 13 || str[ i ] == NULL ) 
		{

			if( bSpace ) {

				token_len = first_space - startpos;

			} else {

				token_len = i - startpos;
			}

			if( token_len > 0 )
			{
				memcpy( tokens[ token_index ], &str[ startpos ], token_len );
			}

			tokens[ token_index ][ token_len ] = NULL;

			startpos = i + 1;
			token_index++;
		}

		bSpace = FALSE;
	}
}
