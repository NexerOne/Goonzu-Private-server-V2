#ifndef _DBLOGPROTOCOL_H
#define _DBLOGPROTOCOL_H

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "GameDB.h"
#include "IDBTransport.h"
#include "ITZNetworkThread.h"

extern char						g_logdbname[];

#define BEGIN_LOG_SP(a)			sprintf( m_szSPName, "%s.dbo.%s", g_logdbname, a );			m_odbc.BeginSP( m_szSPName );

class DBLogProtocol : public ITZNetworkThread
{
public:
	DBLogProtocol();
	~DBLogProtocol();

public:
	void			Init( UI16 usPort, char *szDBIP, char *szDatabase, char *szUserID, char *szUserPW, char* szProcedure );
	BOOL			InitInProcess( GameDBCore::IDBReplySink *pSink, const char *szDBIP, const char *szDatabase, const char *szUserID, const char *szUserPW, const char *szProcedure );
	void			ProcessInProcessPacket( const sPacketHeader *pPacket );
	void			SendGameChannel3Reply( const sPacketHeader *pPacket );

	virtual void	Update();
	virtual void	SessionProc( ITZSession *pSession );

	void			MessageProc();
	
	void			SendPacket( BYTE *pPacket );
private:
	ITZSessionFactory< cLog >	m_SF;

private:
	ITZSession		*m_pSession;
	sPacketHeader	*m_pPacket;
	GameDBCore::IDBReplySink *m_pReplySink;

//#ifdef USE_DBGW
//	DBGW			m_odbc;
//#else
	RichODBC		m_odbc;
//#endif
	char			m_szSPName[ 512 ];
	char			m_szProcudure[ 40 ];
};

#endif
