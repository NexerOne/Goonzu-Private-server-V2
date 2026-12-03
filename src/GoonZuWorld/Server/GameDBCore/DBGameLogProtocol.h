#ifndef _DBGAMELOGPROTOCOL_H
#define _DBGAMELOGPROTOCOL_H

#include "GameDB.h"
#include "ITZNetworkThread.h"

#define BEGIN_LOG_SP(a)			sprintf( m_szSPName, "%s.dbo.%s", g_logdbname, a ); m_odbc.BeginSP( m_szSPName );


class DBGameLogProtocol : public ITZNetworkThread
{
public:
	DBGameLogProtocol();
	~DBGameLogProtocol();

public:
	void			Init( UI16 usPort, char *szDBIP, char *szDatabase, char *szUserID, char *szUserPW );

	virtual void	Update();
	virtual void	SessionProc( ITZSession *pSession );


	void			MessageProc();
	

	void			SendPacket( BYTE *pPacket );
	
private:
	ITZSessionFactory< cGame >	m_SF;

private:
	ITZSession		*m_pSession;
	sPacketHeader	*m_pPacket;

//#ifdef USE_DBGW
//	DBGW			m_odbc;
//#else
	RichODBC		m_odbc;
//#endif

	char			m_szSPName[ 512 ];

public:	
	class stDBMsgPtr
	{
	public:
		void (DBGameLogProtocol::*Func)(void);
	};
	
	stDBMsgPtr *m_pDBMsgPtr;
	void	NullFuncPtr();

public:
	void	PersonalLog();
};

#endif
