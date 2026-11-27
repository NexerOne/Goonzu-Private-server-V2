#include "DBGameProtocol.h"
#include "DBMsg-IPGClient.h"


void DBGameProtocol::GiveCash()
{
	sDBRequest_GiveCash *pRecvMsg = (sDBRequest_GiveCash *)m_pPacket;

	if( givecashcount > 1000 ) return;

	givecashbuffer[ givecashcount ].personid = pRecvMsg->siPersonID;
	memcpy( givecashbuffer[ givecashcount ].id, pRecvMsg->szUserID, MAX_PLAYER_NAME );
	givecashbuffer[ givecashcount ].id[ MAX_PLAYER_NAME - 1 ] = NULL;
	givecashbuffer[ givecashcount ].amount = pRecvMsg->siAmount;

	givecashcount++;

	return;

}
