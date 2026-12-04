#include "LetterMgr.h"
#include "..\..\..\Common\SMLib\LibList\Obj.h"
#include "..\..\..\Common\SMLib\LibList\LibList.h"

CLetterMgr::CLetterMgr() : CLibListMgr( true )
{
	m_siDeleteCount = 0;
	CreateEmptyObj();
}

CLetterMgr::~CLetterMgr()
{
}

void CLetterMgr::Initialize()
{
	return;
}

void CLetterMgr::Destroy()
{
	return;
}

void CLetterMgr::CreateEmptyObj()
{
	CreateMaxEmptyObj( MAX_LETTERMSG_NUM, MAX_LETTERMSG_SIZE );

	return;
}

void CLetterMgr::Clear()
{
	CLibListMgr::Clear();


	return;
}

bool CLetterMgr::Push( TCHAR *strLetterMsg, SI32 titletxtmgr )
{
	if ( strLetterMsg == NULL )
	{
		return false;
	}

	if ( _tcslen( strLetterMsg ) < 1 )
	{
		return false;
	}

	CObj *pTemp = this->PopFrontToEmptyListAndPushBackToExistList();

	stLetterInsert sLetterInsert;	
	StringCchCopy( sLetterInsert.strLetterMsg,	MAX_LETTERMSG_SIZE - 100, strLetterMsg );
	sLetterInsert.siTitleTxtMgr = titletxtmgr;

	pTemp->SetData( (BYTE*)&sLetterInsert, sLetterInsert.sHeader.uiMsgSize );
	return true;			// 쪽지 더 이상 넣을 수가 없는 경우 ( 최대 MAX_LETTERMSG_NUM 로 셑팅되어 있음 )
}

bool CLetterMgr::IsDuplicate( SI32 siLetterIndex )
{
	for ( SI32 i = 0; i < m_siDeleteCount; ++i )
	{
		if ( m_siDeleteSequenceIndex[ i ] == siLetterIndex )
		{
			return true;
		}
	}
	return false;
}


