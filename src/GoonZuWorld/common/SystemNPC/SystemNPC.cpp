
#include "..\..\CommonLogic\CommonLogic.h"
#include "SystemNPC.h"
#include "..\Char\KindInfo\kindinfo.h"

//--------------------------------------
// Common
//------------------------------------- 
#include "..\Quest\Quest.h"

extern cltCommonLogic* pclClient;

cltSystemNPC::cltSystemNPC()
{
	Init();
}

cltSystemNPC::cltSystemNPC( cltSystemNPC* pclSystemNPC )
{
	if ( NULL == pclSystemNPC )
	{
		Init();
		return;
	}

	memcpy( this, pclSystemNPC, sizeof(cltSystemNPC) );
}

cltSystemNPC::~cltSystemNPC()
{

}


void cltSystemNPC::Init()
{
	ZeroMemory( this, sizeof(cltSystemNPC) );
}

void cltSystemNPC::Set( cltSystemNPC* pclSystemNPC )
{
	if ( NULL == pclSystemNPC )
	{
		Init();
		return;
	}

	memcpy( this, pclSystemNPC, sizeof(cltSystemNPC) );
}

void cltSystemNPC::Set( SI32 siKind, SI16 siQuestType, SI32 siExplainNum, SI32 siLocationNum, SI16 siCategory, SI32 siSimpleExplainNum, SI16 siShowNotice, SI32 siNoticeExplainNum, SI32 siNoticeLocationNum, SI16 siMapIndex, SI16 siImageDisplayMode )
{
	m_siKind				= siKind;
	m_siQuestType			= siQuestType;
	m_siExplainNum			= siExplainNum;
	m_siLocationNum			= siLocationNum;
	m_siCategory			= siCategory;
	m_siSimpleExplainNum	= siSimpleExplainNum;
	m_siShowNotice			= siShowNotice;
	m_siNoticeExplainNum	= siNoticeExplainNum;
	m_siNoticeLocationNum	= siNoticeLocationNum;
	m_siMapIndex			= siMapIndex;
	m_siImageDisplayMode	= siImageDisplayMode;

}

bool cltSystemNPC::GetExplainText( TCHAR* pszBuffer, SI32 siBufferSize )
{
	if ( (NULL == pszBuffer) || (0 >= siBufferSize) )
	{
		return false;
	}


	bool	bBufCopy		= false; // 아래있는 버퍼에서 복사할것인지 아니면 그냥 텍스트 메니져에서 복사할것인지
	TCHAR	szTempBuf[512]	= { '\0', };


	if ( pclClient->GetUniqueFromHash(TEXT( "KIND_HONGILDONG" )) == m_siKind 
		|| pclClient->GetUniqueFromHash(TEXT( "KIND_WAITINGWOMAN" )) == m_siKind 
		|| pclClient->GetUniqueFromHash(TEXT( "KIND_CHINAMERCHANT" )) == m_siKind 
		|| pclClient->GetUniqueFromHash(TEXT( "KIND_DAILYQUEST" )) == m_siKind 
		
	)
	{
		TCHAR* pszText = GetTxtFromMgr( m_siExplainNum );

		StringCchPrintf( szTempBuf, 512, pszText, VILLAGE_PROFIT_RATE_FOR_MERCHANT, '%' );

		bBufCopy = true;
	}
	else if ( pclClient->GetUniqueFromHash(TEXT( "KIND_WENNYOLDMAN" )) == m_siKind )
	{
		TCHAR	szTempBuf2[128]	= { '\0', };
		TCHAR*	pszText			= GetTxtFromMgr( m_siExplainNum );

		g_JYLibFunction.SetNumUnit( VILLAGE_PROFIT_FOR_WENNYOLDMAN, szTempBuf2, 128 );
		StringCchPrintf( szTempBuf, 512, pszText, szTempBuf2 );

		bBufCopy = true;
	}
	else if ( pclClient->GetUniqueFromHash(TEXT( "KIND_INVESTMENT" )) == m_siKind )
	{
		TCHAR	szTempBuf2[128]	= { '\0', };
		TCHAR*	pszText			= GetTxtFromMgr( m_siExplainNum );

		g_JYLibFunction.SetNumUnit( VILLAGE_PROFIT_FOR_INVESTMENT, szTempBuf2, 128 );
		StringCchPrintf( szTempBuf, 512, pszText, szTempBuf2 );

		bBufCopy = true;
	}


	if ( true == bBufCopy )
	{
		StringCchCopy( pszBuffer, siBufferSize, szTempBuf );
	}
	else
	{
		StringCchCopy( pszBuffer, siBufferSize, GetTxtFromMgr(m_siExplainNum) );
	}

	return true;
}

//==============================================================================================================================================
// 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 경계선 
//==============================================================================================================================================

cltSystemNPCManager::cltSystemNPCManager()
{
	Init();

	LoadSystemNPCInfo();
}

cltSystemNPCManager::~cltSystemNPCManager()
{

}

void cltSystemNPCManager::Init()
{
	ZeroMemory( this, sizeof(cltSystemNPCManager) );
}

bool cltSystemNPCManager::LoadSystemNPCInfo()
{
	NDataLoader		clDataLoader;
	BOOL			bLoadFile	= false;
	NTCHARString64	strFile("Data\\SystemNPCInfo.txt");


	//KHY - 0809 - 텍스트 리소스 암호화.
	if( pclClient->IsWhereServiceArea( ConstSwitch_TextEncryption ) )
	{
		bLoadFile = clDataLoader.LoadDataFromCryptFile( strFile );
	}
	else
	{
		bLoadFile = clDataLoader.LoadDataFromFile( strFile );
	}

	if (!bLoadFile)
	{
		MsgBox(TEXT("LoadSystemNPCInfo()"), TEXT("LoadError:[%s]"), (TCHAR*)strFile);
		return false;
	}	

	TCHAR	szKind[128]			= { '\0', };
	TCHAR	szQuestType[128]	= { '\0', };
	SI32	siExplainNum		= 0;
	SI32	siLocationNum		= 0;
	TCHAR	szCategory[64]		= { '\0', };
	SI32	siSimpleExplainNum	= 0;
	SI32	siShowNotice		= 0;
	SI32	siNoticeExplainNum	= 0;
	SI32	siNoticeLocationNum	= 0;
	SI32	siMapIndex			= 0;
	SI32	siImageDisplayMode	= 0;

	NDataTypeInfo pDataTypeInfo[] = 
	{
		NDATA_MBSTRING,	szKind,					128,
		NDATA_MBSTRING,	szQuestType,			128,
		NDATA_INT32,	&siExplainNum,			4,
		NDATA_INT32,	&siLocationNum,			4,
		NDATA_MBSTRING,	szCategory,				64,
		NDATA_INT32,	&siSimpleExplainNum,	4,
		NDATA_INT32,	&siShowNotice,			4,
		NDATA_INT32,	&siNoticeExplainNum,	4,
		NDATA_INT32,	&siNoticeLocationNum,	4,
		NDATA_INT32,	&siMapIndex,			4,
		NDATA_INT32,	&siImageDisplayMode,	4,
		0,0,0
	};

	clDataLoader.RegDataType(pDataTypeInfo);

	while( !clDataLoader.IsEndOfData() ) 
	{
		if( clDataLoader.ReadData())
		{
			cltSystemNPC clSystemNPC;

			clSystemNPC.m_siKind				= pclClient->GetUniqueFromHash( szKind );
			clSystemNPC.m_siQuestType			= pclClient->pclQuestManager->ConvertQuestTypeTextToNum( szQuestType );
			clSystemNPC.m_siExplainNum			= siExplainNum;
			clSystemNPC.m_siLocationNum			= siLocationNum;
			clSystemNPC.m_siCategory			= ConvertCategoryTextToNum( szCategory );
			clSystemNPC.m_siSimpleExplainNum	= siSimpleExplainNum;
			clSystemNPC.m_siShowNotice			= siShowNotice;
			clSystemNPC.m_siNoticeExplainNum	= siNoticeExplainNum;
			clSystemNPC.m_siNoticeLocationNum	= siNoticeLocationNum;
			clSystemNPC.m_siMapIndex			= siMapIndex;
			clSystemNPC.m_siImageDisplayMode	= siImageDisplayMode;

			Add( &clSystemNPC );
		}
	}


	return true;
}

bool cltSystemNPCManager::Add( cltSystemNPC* pclSystemNPC )
{
	for ( SI32 siIndex=0; siIndex<MAX_SYSTEM_NPC_NUMBER; ++siIndex )
	{
		if ( 0 == clSystemNPC[siIndex].m_siKind )
		{
			clSystemNPC[ siIndex ].Set( pclSystemNPC );
			return true;
		}
	}

#ifdef _DEBUG
	NTCHARString64	strCaption( TEXT("범위오류") );
	NTCHARString256 strText( TEXT("MAX_SYSTEM_NPC_NUMBER 범위를 초과하였습니다") );

	MessageBox(NULL, strText, strCaption, MB_ICONWARNING | MB_OK );
#endif

	return false;
}

SI16 cltSystemNPCManager::ConvertCategoryTextToNum( TCHAR* pszCategory )
{
	if ( NULL == pszCategory )
	{
		return CATEGORY_NONE;
	}

	if     ( _tcscmp(pszCategory, "CATEGORY_NONE")			== 0 )	return CATEGORY_NONE;
	else if( _tcscmp(pszCategory, "CATEGORY_BEGINNER")		== 0 )	return CATEGORY_BEGINNER;
	else if( _tcscmp(pszCategory, "CATEGORY_MANUFACTURE")	== 0 )	return CATEGORY_MANUFACTURE;
	else if( _tcscmp(pszCategory, "CATEGORY_WORLD")			== 0 )	return CATEGORY_WORLD;

#ifdef _DEBUG
	else
	{
		NTCHARString256 strText( pszCategory );
		NTCHARString64	strCaption( TEXT("Error SystemNPCInfo.txt") );

		strText += TEXT(" Type Not Found");

		MessageBox(NULL, strText, strCaption, MB_ICONWARNING | MB_OK );
	}
#endif

	return CATEGORY_NONE;

}

bool cltSystemNPCManager::GetSystemNPCListFormCategory( SI16 siCategory, cltSystemNPC* pclSystemNPCList, SI32 siListCount )
{
	if ( (CATEGORY_NONE > siCategory) || (CATEGORY_MAX <= siCategory) )
	{
		return false;
	}

	if ( (NULL == pclSystemNPCList) || (0 >= siListCount) )
	{
		return false;
	}


	SI32 siCount = 0;

	for ( SI32 siIndex=0; siIndex<MAX_SYSTEM_NPC_NUMBER; ++siIndex )
	{
		if ( siCategory == clSystemNPC[siIndex].m_siCategory )
		{
			pclSystemNPCList[ siCount++ ].Set( &clSystemNPC[siIndex] );
		}

		if ( siListCount <= siCount )
		{
			break;
		}
	}

	return true;
}

bool cltSystemNPCManager::GetSystemNPCListForShowNotice( OUT cltSystemNPC* pclSystemNPCList, IN SI32 siListCount )
{
	if ( (NULL == pclSystemNPCList) || (0 >= siListCount) )
	{
		return false;
	}

	SI32 siCount = 0;

	for ( SI32 siIndex=0; siIndex<MAX_SYSTEM_NPC_NUMBER; ++siIndex )
	{
		if ( (0 < clSystemNPC[siIndex].m_siShowNotice)
			&& (0 <= clSystemNPC[siIndex].m_siQuestType)
			&& (MAX_QUEST_TYPE > clSystemNPC[siIndex].m_siQuestType) )
		{
			pclSystemNPCList[ siCount++ ].Set( &clSystemNPC[siIndex] );
		}

		if ( siListCount <= siCount )
		{
			break;
		}
	}

	return true;

}

bool cltSystemNPCManager::FindSystemNPCInfoFromNPCKind( IN SI32 siKind, OUT cltSystemNPC* pclSystemNPC )
{
	if ( (0 >= siKind) || (NULL == pclSystemNPC) )
	{
		return false;
	}

	for ( SI32 siIndex=0; siIndex< MAX_SYSTEM_NPC_NUMBER; ++siIndex )
	{
		if ( clSystemNPC[ siIndex ].m_siKind == siKind )
		{
			pclSystemNPC->Set( &clSystemNPC[ siIndex ] );
			return true;
		}
	}

	return false;

}

bool cltSystemNPCManager::FindSystemNPCInfoFromQuestType( IN SI32 siQuestType, OUT cltSystemNPC* pclSystemNPC )
{
	if ( (QUEST_TYPE_NONE >= siQuestType) || (MAX_QUEST_TYPE <= siQuestType) )
	{
		return false;
	}

	if ( NULL == pclSystemNPC )
	{
		return false;
	}


	for ( SI32 siIndex=0; siIndex< MAX_SYSTEM_NPC_NUMBER; ++siIndex )
	{
		if ( clSystemNPC[ siIndex ].m_siQuestType == siQuestType )
		{
			pclSystemNPC->Set( &clSystemNPC[ siIndex ] );
			return true;
		}
	}

	return false;

}
