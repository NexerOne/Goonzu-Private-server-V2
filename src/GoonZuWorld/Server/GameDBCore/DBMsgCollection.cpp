#include "DBGameProtocol.h"
#include "DBMsg-Collection.h"

void DBGameProtocol::CollectionLoad()
{
	sDBRequest_CollectionLoad* pRecvMsg = (sDBRequest_CollectionLoad*)m_pPacket;

	sDBResponse_CollectionLoad sendMsg;
	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_COLLECTION_LOAD;
	sendMsg.packetHeader.usSize = sizeof(sendMsg);
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siResult = 1;

	BEGIN_SP("rsp_CollectionLoad")
		m_odbc.SetParam(SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID));
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData(&sendMsg.siEquipTitleType, 0);
		m_odbc.GetData(&sendMsg.siEquipTitleIndex, 0);
	END_FETCHDATA()

	BEGIN_NEXTRECORDSET()
		BEGIN_FETCHDATA()
			SI16 colType = 0, colIdx = 0;
			m_odbc.GetData(&colType, 0);
			m_odbc.GetData(&colIdx, 0);
			if (colType >= 0 && colType < DB_COLLECTION_CAT_COUNT &&
				colIdx >= 0 && colIdx < DB_COLLECTION_BYTE_PER_CAT * 8)
			{
				sendMsg.byBits[colType][colIdx >> 3] |= (BYTE)(1 << (colIdx & 7));
			}
		END_FETCHDATA()
	END_NEXTRECORDSET()

	SendPacket((BYTE*)&sendMsg);
}

void DBGameProtocol::CollectionRegister()
{
	sDBRequest_CollectionRegister* pRecvMsg = (sDBRequest_CollectionRegister*)m_pPacket;

	sDBResponse_CollectionRegister sendMsg;
	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_COLLECTION_REGISTER;
	sendMsg.packetHeader.usSize = sizeof(sendMsg);
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siType = pRecvMsg->siType;
	sendMsg.siIndex = pRecvMsg->siIndex;

	BEGIN_SP("rsp_CollectionRegister")
		m_odbc.SetParam(SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID));
		m_odbc.SetParam(SQL_SMALLINT, &pRecvMsg->siType, sizeof(pRecvMsg->siType));
		m_odbc.SetParam(SQL_SMALLINT, &pRecvMsg->siIndex, sizeof(pRecvMsg->siIndex));
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData(&sendMsg.siResult, 0);
		m_odbc.GetData(&sendMsg.siType, 0);
		m_odbc.GetData(&sendMsg.siIndex, 0);
	END_FETCHDATA()

	SendPacket((BYTE*)&sendMsg);
}

void DBGameProtocol::CollectionTitleSet()
{
	sDBRequest_CollectionTitleSet* pRecvMsg = (sDBRequest_CollectionTitleSet*)m_pPacket;

	sDBResponse_CollectionTitleSet sendMsg;
	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_COLLECTION_SETTITLE;
	sendMsg.packetHeader.usSize = sizeof(sendMsg);
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siTitleType = pRecvMsg->siTitleType;
	sendMsg.siTitleIndex = pRecvMsg->siTitleIndex;

	BEGIN_SP("rsp_CollectionTitleSet")
		m_odbc.SetParam(SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID));
		m_odbc.SetParam(SQL_SMALLINT, &pRecvMsg->siTitleType, sizeof(pRecvMsg->siTitleType));
		m_odbc.SetParam(SQL_SMALLINT, &pRecvMsg->siTitleIndex, sizeof(pRecvMsg->siTitleIndex));
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData(&sendMsg.siResult, 0);
		m_odbc.GetData(&sendMsg.siTitleType, 0);
		m_odbc.GetData(&sendMsg.siTitleIndex, 0);
	END_FETCHDATA()

	SendPacket((BYTE*)&sendMsg);
}
