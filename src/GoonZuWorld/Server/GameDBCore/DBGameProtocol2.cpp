#include "DBGameProtocol2.h"
#include "DBMsg.h"
#include "DBMsg-Web.h"

#define DBMessageMap(AAA,BBB) m_pDBMsgPtr[AAA].Func = &DBGameProtocol2::BBB

DBGameProtocol2::DBGameProtocol2()
{
	m_pSession = NULL;
	m_pPacket = NULL;
	m_pReplySink = NULL;
	m_pDBMsgPtr = new stDBMsgPtr[DBMSG_END];
	if(m_pDBMsgPtr == NULL)
		MessageBox(NULL, "함수포인터 할당 실패", NULL, MB_OK);
	else
	{
		// 알 수 없는 메시지가 왔을때 처리할 함수를 할당해 준다.
		for(int i = 0; i < DBMSG_END; i++)
			m_pDBMsgPtr[i].Func = &DBGameProtocol2::NullFuncPtr;

		DBMessageMap(DBMSG_REQUEST_NEWS, News);
	}
}

DBGameProtocol2::~DBGameProtocol2()
{
	m_odbc.Disconnect();
	if(m_pDBMsgPtr != NULL)
		delete [] m_pDBMsgPtr;
}


void DBGameProtocol2::Init( UI16 usPort, char *szDBIP, char *szDatabase, char *szUserID, char *szUserPW )
{
	m_odbc.Connect( "SQL Server", szDBIP, szDatabase, szUserID, szUserPW );

	m_SF.CreateFactory( GetSessionManager(), 1, 5000 * 1000, 5000 * 1000 );
	
	GetNetIOCP()->CreateIOCP( GetSessionManager(), 1 );
	
	GetListen()->CreateListen( GetSessionManager(), usPort, "127.0.0.1" );

	SetFPS( 80 );
}

BOOL DBGameProtocol2::InitInProcess( GameDBCore::IDBReplySink *pSink, const char *szDBIP, const char *szDatabase, const char *szUserID, const char *szUserPW )
{
	m_pReplySink = pSink;
	return m_odbc.Connect( "SQL Server", const_cast<char*>(szDBIP), const_cast<char*>(szDatabase), const_cast<char*>(szUserID), const_cast<char*>(szUserPW) );
}

void DBGameProtocol2::ProcessInProcessPacket( const sPacketHeader *pPacket )
{
	if( pPacket == NULL ) return;
	m_pPacket = const_cast<sPacketHeader*>(pPacket);
	MessageProc();
	InterlockedIncrement( (LPLONG)&g_requestCount );
}

void DBGameProtocol2::Update()
{
	
}

void DBGameProtocol2::MessageProc()
{
	if( m_pPacket == NULL ) return;

	if(m_pPacket->usCmd >= 0 && m_pPacket->usCmd < DBMSG_END)
	{
		(this->*(this->m_pDBMsgPtr[m_pPacket->usCmd].Func))();
	}
	else
	{
		NullFuncPtr();
	}
}




void DBGameProtocol2::SessionProc( ITZSession *pSession )
{
	m_pSession = pSession;

	SI32 count = pSession->GetRecvBuffer()->GetPacketCount();

	// 현재 버퍼에 있는 패킷 개수 만큼 메시지 처리 루틴 반복 
	for( int i = 0; i < count; ++i ) 
	{
		// 버퍼에서 패킷을 하나 꺼내온다 
		m_pPacket = (sPacketHeader *)( pSession->GetRecvBuffer()->GetFirstPacket() );
																								
		if( m_pPacket == NULL ) return;	// 패킷이 없으면 나간다

		MessageProc();

		InterlockedIncrement( (LPLONG)&g_requestCount );

		static int s_retryCount = 0;
		if(!m_odbc.GetReconnectStat() || ++s_retryCount > 1)
		{
			s_retryCount = 0;
			pSession->GetRecvBuffer()->RemoveFirstPacket();
		}

	}

}

void DBGameProtocol2::SendPacket( BYTE *pPacket )
{
	if( m_pReplySink != NULL ) {
		m_pReplySink->OnGameDB2Reply( reinterpret_cast<const sPacketHeader*>(pPacket) );
		InterlockedIncrement( (LPLONG)&g_responseCount );
		return;
	}
	m_pSession->GetSendBuffer()->Write( pPacket );

	InterlockedIncrement( (LPLONG)&g_responseCount );
}

void DBGameProtocol2::NullFuncPtr()
{
	char buffer[128];
	sprintf(buffer, "Not Defined Msg:%d", m_pPacket->usCmd);
	OutputDebugString(buffer);
}
