#include "DBGameProtocol.h"
#include "DBMsg-ItemMall.h"
#include "BillInterfaces.h"
#include "BillManager_Germany.h"

//const char* szServerIP = "222.122.40.29";
const char* szServerIP = "10.10.30.32";
const char* szServerPort = "50050";

// 한게임 설정 정보 - 빌링 모드
extern SI32					g_BillingMode;

//KHY - 0304 - 중국 NHNChinaBilling - 



extern char		g_szServiceArea[12];
extern char		g_szServiceMode[8];

void DBGameProtocol::ItemMallExistence()
{
	// 받은 패킷
	sDBRequest_ItemMallExistence *pRecvMsg = (sDBRequest_ItemMallExistence *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallExistence sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLEXISTENCE;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallExistence" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
	END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
	m_odbc.GetData( &sendMsg.siPersonID, 0 );
	m_odbc.GetData( &siExistence, 0 );
	END_FETCHDATA()

		sendMsg.bExistence = (siExistence == 1) ? true : false;

	// send
	SendPacket( (BYTE *)&sendMsg );
}

void DBGameProtocol::ItemMallItemList()
{
	// 받은 패킷
	sDBRequest_ItemMallItemList *pRecvMsg = (sDBRequest_ItemMallItemList *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallItemList sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLITEMLIST;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	char szTotalRecord[11]; ZeroMemory(szTotalRecord, sizeof(szTotalRecord));
	char szItemName[51]; ZeroMemory(szItemName, sizeof(szItemName));
	SI32 siItemCount = 0;
	SI32 siItemNum = 0;
	SI32 siReceiptNum = 0;
	SI32 siOrderCount = 0;



	/*
	입력 변수 : @PersonID, @ListPage
		츨력 변수:	total_record -- varchar(10) // 총 100개라면 '100'으로 들어가 있음.
		item_seq -- INT				// 구매번호
		item_unique -- SMALLINT		// 아이템종류
		item_num -- SMALLINT		// 총 구매수량
		item_name -- VARCHAR(50)	// 게임서버로 리턴할 필요 없음
		receipt_num -- SMALLINT		// 이미 수령한 수량
		order_count -- SMALLINT		// 구매횟수

		남은 아이템수량은 item_num * order_count - receipt_num 임.
		*/
		// DB Query
	BEGIN_SP( "rsp_ItemMallItemList" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siMaxListItemNum, sizeof(pRecvMsg->siMaxListItemNum) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siListPage, sizeof(pRecvMsg->siListPage) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		if(siItemCount >= MAX_ITEMNUM_PER_ITEMMALL)
			continue;

		m_odbc.GetData( &sendMsg.siTotalItemNum , 0 );
		m_odbc.GetData( &sendMsg.siItemID[siItemCount], 0 );
		m_odbc.GetData( &sendMsg.clItem[siItemCount].siUnique, 0 );
		m_odbc.GetData( &siItemNum, 0 );
		m_odbc.GetData( szItemName, sizeof(szItemName) );
		m_odbc.GetData( &siReceiptNum, 0 );
		m_odbc.GetData( &sendMsg.clItem[siItemCount].uiDateUseDay, 0 );

		sendMsg.clItem[siItemCount].siItemNum = siItemNum - siReceiptNum;
		siItemCount++;
	END_FETCHDATA()

	sendMsg.siResult = (siItemCount > 0) ? 1 : 0;
	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siListPage = pRecvMsg->siListPage;



	// send
	SendPacket( (BYTE *)&sendMsg );
}

void DBGameProtocol::ItemMallGetItem()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem *pRecvMsg = (sDBRequest_ItemMallGetItem *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bPossession = pRecvMsg->bPossession; 
	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItem" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siItemID, sizeof(pRecvMsg->siItemID) );
		SetItemParam( &pRecvMsg->clItem );
		m_odbc.SetParam( SQL_BIT, &(pRecvMsg->bCreateSID),	sizeof(pRecvMsg->bCreateSID) );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( &sendMsg.siPersonID, 0 );
		m_odbc.GetData( &sendMsg.siInvPos, 0 );
		m_odbc.GetData( &sendMsg.siItemID, 0 );
		GetItemData( &sendMsg.clItem );
		m_odbc.GetData( &sendMsg.bPossession, 0 );
	END_FETCHDATA()

		// send
		SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "Success : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}

void DBGameProtocol::NewsChatAdmission()
{
	// 받은 패킷
	sDBRequest_NewsChatAddmission *pRecvMsg = (sDBRequest_NewsChatAddmission *)m_pPacket;

	// 보낼 패킷
	sDBResponse_NewsChatAddmission sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_NEWSCHATADDMISSION;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bUseColorNews = pRecvMsg->bUseColorNews;

	// DB Query
	BEGIN_SP( "rsp_PersonItemNewsChatAdmission" )
		m_odbc.SetParam( SQL_INTEGER, &(pRecvMsg->siPersonID),			sizeof(pRecvMsg->siPersonID) );
	m_odbc.SetParam( SQL_SMALLINT, &(pRecvMsg->siInvPos),			sizeof(pRecvMsg->siInvPos) );
	SetItemParam( &pRecvMsg->clItem );
	END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
	m_odbc.GetData( &sendMsg.siPersonID, 0 );
	m_odbc.GetData( &sendMsg.siInvPos, 0 );
	GetItemData( &sendMsg.clItem );
	END_FETCHDATA()

		memcpy(sendMsg.szChatText, pRecvMsg->szChatText, sizeof(sendMsg.szChatText));

	// send
	SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "ItemPos = %d, Amount = %d, LeftItemNum = %d, %s"
			, pRecvMsg->siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, pRecvMsg->szChatText
			);
		sDBLogMsg_QueryString LogMsg( "NewsChat Admission", sendMsg.siPersonID, NULL, pRecvMsg->clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}

void DBGameProtocol::NoLimitTicketWarp()
{
	// 받은 패킷
	sDBRequest_NoLimitTicket_Warp *pRecvMsg = (sDBRequest_NoLimitTicket_Warp *)m_pPacket;

	// 보낼 패킷
	sDBResponse_NoLimitTicket_Warp sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_NOLIMITTICKET_WARP;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	// DB Query
	BEGIN_SP( "rsp_TicketService" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siType, sizeof(pRecvMsg->siType) );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bUsing, sizeof(pRecvMsg->bUsing) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siDateVary, sizeof(pRecvMsg->siDateVary) );
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
		SetItemParam( &pRecvMsg->clItem );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( &sendMsg.siPersonID, 0 );
		m_odbc.GetData( &sendMsg.siType, 0 );
		m_odbc.GetData( &sendMsg.bUsing, 0 );
		m_odbc.GetData( &sendMsg.siDateVary, 0 );
		m_odbc.GetData( &sendMsg.siInvPos, 0 );
		GetItemData( &sendMsg.clItem );
	END_FETCHDATA()

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Type = %d, Using = %d, DataVary = %d, InvPos = %d"
		, pRecvMsg->siType, pRecvMsg->bUsing, pRecvMsg->siDateVary, pRecvMsg->siInvPos
		);
	sDBLogMsg_QueryString LogMsg("Ticket Service", pRecvMsg->siPersonID, NULL, pRecvMsg->clItem.siUnique, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::CheckAccountID()
{
	// 받은 패킷
	sDBRequest_Check_AccountID *pRecvMsg = (sDBRequest_Check_AccountID *)m_pPacket;

	// 보낼 패킷
	sDBResponse_Check_AccountID sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_CHECK_ACCOUNTID;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	// DB Query
	BEGIN_SP( "rsp_ItemMallCheckAccountID" )
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siServerUnique, sizeof(pRecvMsg->siServerUnique) );
		m_odbc.SetParam( SQL_VARCHAR,   pRecvMsg->szCharName,     sizeof(pRecvMsg->szCharName) );
	END_SP()

		EXEC_SQL()

		char szUserName[MAX_PLAYER_NAME] = "";
	char szNickName[MAX_PLAYER_NAME] = "";
	SI32 siAuth = 0;

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( sendMsg.szAccountID, sizeof(sendMsg.szAccountID) );
	END_FETCHDATA()

	sendMsg.siPersonID		= pRecvMsg->siPersonID;
	sendMsg.siServerUnique	= pRecvMsg->siServerUnique;
	memcpy(sendMsg.szCharName,		pRecvMsg->szCharName,	sizeof(sendMsg.szCharName) );
	memcpy(sendMsg.szAccountName,	sendMsg.szAccountID,	sizeof(sendMsg.szAccountName) );

	// send
	SendPacket( (BYTE *)&sendMsg );
}

void DBGameProtocol::ItemMallGiftItem()
{
	// 받은 패킷
	sDBRequest_ItemMall_Giftitem *pRecvMsg = (sDBRequest_ItemMall_Giftitem *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Giftitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_GIFTITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	SI32 siRealMoney	= 0;
	SI32 siBonusMoney	= 0;
	SI32 siEventMoney	= 0;
	SI32 siResult		= -99;
	SI32 siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice	= 0;
	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siEventPrice,			sizeof(siEventPrice) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

			if (siCheckBuyPrice != 1)
			{
				return;
			}
	}

	// DB Query
	BEGIN_SP( "rsp_ItemMallGIftItem" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
	m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
	m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
	m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szGetAccountID, sizeof(pRecvMsg->szGetAccountID) );
	m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
	m_odbc.SetParam( SQL_INTEGER, &siTotalPrice, sizeof(siTotalPrice) );
	m_odbc.SetParam( SQL_INTEGER, &siRealMoney, sizeof(siRealMoney) );
	m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, sizeof(siBonusMoney) );
	m_odbc.SetParam( SQL_INTEGER, &siEventMoney, sizeof(siEventMoney) );
	m_odbc.SetParam( SQL_VARCHAR, szTxCode, sizeof(szTxCode) );
	m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szComment, sizeof(pRecvMsg->szComment) );
	m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP, sizeof(pRecvMsg->szIP) );
	END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
		m_odbc.GetData( &siResult, 0 );
	END_FETCHDATA()

		sendMsg.siCash = siRealMoney + siBonusMoney;
	sendMsg.siEventCash = siEventMoney;

	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;

	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	sendMsg.siGetServerUnique = pRecvMsg->siGetServerUnique;
	sendMsg.siItemImageFont = pRecvMsg->siItemImageFont;
	memcpy( sendMsg.szGetAccountID, pRecvMsg->szGetAccountID, sizeof(sendMsg.szGetAccountID) );
	memcpy( sendMsg.szGetCharName, pRecvMsg->szGetCharName, sizeof(sendMsg.szGetCharName) );
	memcpy( sendMsg.szComment, pRecvMsg->szComment, sizeof(sendMsg.szComment) );

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, , TxCode = %s, Comments = %s, IP = %s, ServerUnique = %d, ToCharName = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szGetAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szComment, pRecvMsg->szIP,sendMsg.siGetServerUnique,sendMsg.szGetCharName
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Gift Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::ItemMallBuyItem()
{
	// 받은 패킷
	sDBRequest_ItemMall_Buyitem *pRecvMsg = (sDBRequest_ItemMall_Buyitem *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Buyitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_BUYITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	SI32 siRealMoney	= 0;
	SI32 siBonusMoney	= 0;
	SI32 siEventMoney	= 0;
	SI32 siResult		= -99;
	SI32 siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice	= 0;

	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siEventPrice,			sizeof(siEventPrice) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

			if (siCheckBuyPrice != 1)
			{
				return;
			}
	}

	// DB Query
	BEGIN_SP( "rsp_ItemMallBuyItem" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &siTotalPrice, sizeof(pRecvMsg->siProductPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siRealMoney, sizeof(siRealMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, sizeof(siBonusMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siEventMoney, sizeof(siEventMoney) );
		m_odbc.SetParam( SQL_VARCHAR, szTxCode, sizeof(szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP, sizeof(pRecvMsg->szIP) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &siResult, 0 );
	END_FETCHDATA()

	sendMsg.siCash = siRealMoney + siBonusMoney;
	sendMsg.siEventCash = siEventMoney;

	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;

	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, TxCode = %s, IP = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szMyAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szIP
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Buy Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::ItemMallItemInfo()
{
	// 받은 패킷
	sDBRequest_Get_ItemMall_ItemInfo *pRecvMsg = (sDBRequest_Get_ItemMall_ItemInfo *)m_pPacket;

	// 보낼 패킷
	sDBResponse_Get_ItemMall_ItemInfo sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_GET_ITEMMALL_ITEMINFO;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	// DB Query
	BEGIN_SP( "rsp_ItemMallItemInfo" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
	m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siGroupKey, sizeof(pRecvMsg->siGroupKey) );
	END_SP()

		EXEC_SQL()

		SI32 siCount = 0;
	BEGIN_FETCHDATA()
		if(siCount >= 3) continue;
	GetItemMallDateItemInfo( &sendMsg.clItemData[siCount] );
	siCount++;
	END_FETCHDATA()

		sendMsg.siResult = 1;
	sendMsg.siPersonID = pRecvMsg->siPersonID;

	// send
	SendPacket( (BYTE *)&sendMsg );
}

void DBGameProtocol::ItemMallSelPGList()
{
	// 받은 패킷
	sDBRequest_Get_Sel_PGList *pRecvMsg = (sDBRequest_Get_Sel_PGList *)m_pPacket;

	// 보낼 패킷
	sDBResponse_Get_Sel_PGList sendMsg;


	sendMsg.packetHeader.usCmd  = DBMSG_RESPONSE_GET_SEL_PGLIST;
	sendMsg.packetHeader.usSize = sizeof(sendMsg);
	sendMsg.usCharID			= pRecvMsg->usCharID;

	sendMsg.siPersonID			= pRecvMsg->siPersonID;
	sendMsg.siMainCategory		= pRecvMsg->siMainCategory;
	sendMsg.siSubCategory		= pRecvMsg->siSubCategory;
	memcpy( sendMsg.szType, pRecvMsg->szType, sizeof(sendMsg.szType) );
	sendMsg.siPage				= pRecvMsg->siPage;

	// DB Query
	BEGIN_SP( "rsp_ItemMallPGList_Main" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID,			sizeof(pRecvMsg->siPersonID)		 );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siMainCategory,		sizeof(pRecvMsg->siMainCategory)	 );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siSubCategory,			sizeof(pRecvMsg->siSubCategory)		 );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szType,					sizeof(pRecvMsg->szType)			 );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPage,				sizeof(pRecvMsg->siPage)			 );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->siAllowGrownUpItem,	sizeof(pRecvMsg->siAllowGrownUpItem) );
	END_SP()
	
	EXEC_SQL()
		SI32 siMaxRowcount	= 0;
		SI32 siCurRowcount	= 0;
	BEGIN_FETCHDATA()
		m_odbc.GetData( &siMaxRowcount, 0 );
		GetItemMallListData( &sendMsg.clListData[siCurRowcount] );
		siCurRowcount++;
	END_FETCHDATA()
	
	sendMsg.siResult = 1;

	if(siMaxRowcount > 0) siMaxRowcount -= 1; // 정확한 페이지수를 구하기 위해 하나를 뺀후 나눈다.

	sendMsg.siMaxPage = siMaxRowcount / 6 + 1;	// 한 페이지에 6개로 고정되어있음.



	for( int j = 0; j < MAX_ITEMMALL_LIST_NUM; j++)
	{
		if(sendMsg.clListData[j].siProductKey > 0)
		{
			BEGIN_SP( "rsp_ItemMallPGList_Sub" )
				m_odbc.SetParam( SQL_INTEGER, &sendMsg.clListData[j].siProductKey, sizeof(sendMsg.clListData[j].siProductKey) );
			END_SP()

			EXEC_SQL()
				SI32	siCount		= 0;
				SI32	siItemSeq	= 0;	// 게임에서는 사용하지 않는다.
				TCHAR	szItemName[50];
				SI16	siUseDay	= 0;
			BEGIN_FETCHDATA()
				if(siCount > MAX_ITEMMALL_SET_NUM) continue;
				m_odbc.GetData( &siItemSeq,										0 );
				m_odbc.GetData( &sendMsg.clItemData[j].siUnique[siCount],		0 );
				m_odbc.GetData( &sendMsg.clItemData[j].siItemNum[siCount],		0 );
				m_odbc.GetData( szItemName,										0 );
				m_odbc.GetData( &siUseDay,										0 );
				m_odbc.GetData( &sendMsg.clItemData[j].siLimitLevel[siCount],	0 );
				siCount++;
			END_FETCHDATA()
		}
	}
	// send
	SendPacket( (BYTE *)&sendMsg );
}


void DBGameProtocol::ItemMallMyCashInfo()
{
	// 받은 패킷
	SDBRequest_Get_MyCash_Info *pRecvMsg = (SDBRequest_Get_MyCash_Info *)m_pPacket;

	// 보낼 패킷
	SDBResponse_Get_MyCash_Info sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_GET_MYCASH_INFO;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	// DB Query
	BEGIN_SP( "rsp_ItemMallMyCashGet" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
	m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
	END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siCash, 0 );
	END_FETCHDATA()

		sendMsg.siResult = 1;
	sendMsg.siEventCash = 0;

	// send
	SendPacket( (BYTE *)&sendMsg );
}

//============================================
// 글로벌버전용 아이템구매, 선물 메세지핸들러
//============================================
void DBGameProtocol::ItemMallGiftItem_Global()
{
	// 받은 패킷
	sDBRequest_ItemMall_Giftitem_Global *pRecvMsg = (sDBRequest_ItemMall_Giftitem_Global *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Giftitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_GIFTITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	long siRealMoney	= 0;
	long siBonusMoney	= 0;
	long siEventMoney	= 0;
	SI32 siResult		= -99;
	long siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice	= 0;
	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siEventPrice,			sizeof(siEventPrice) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

			if (siCheckBuyPrice != 1)
			{
				return;
			}
	}

	bCheck = ItemMallIPGProcess(pRecvMsg->szMyAccountID, &siTotalPrice, &siRealMoney, &siBonusMoney, &siEventMoney, 
		szTxCode, pRecvMsg->siProductKey, pRecvMsg->szItemName, pRecvMsg->szIP, pRecvMsg->siProductNum);

	if (bCheck == true)
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallGIftItemGlobal" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szGetAccountID, sizeof(pRecvMsg->szGetAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &siTotalPrice, sizeof(siTotalPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siRealMoney, sizeof(siRealMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, sizeof(siBonusMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siEventMoney, sizeof(siEventMoney) );
		m_odbc.SetParam( SQL_VARCHAR, szTxCode, sizeof(szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szComment, sizeof(pRecvMsg->szComment) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP, sizeof(pRecvMsg->szIP) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siResult, 0 );
		END_FETCHDATA()

			sendMsg.siCash = siRealMoney + siBonusMoney;
		sendMsg.siEventCash = siEventMoney;
	}
	else
	{
		siResult = -97;
	}

	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;

	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	sendMsg.siGetServerUnique = pRecvMsg->siGetServerUnique;
	sendMsg.siItemImageFont = pRecvMsg->siItemImageFont;
	memcpy( sendMsg.szGetAccountID, pRecvMsg->szGetAccountID, sizeof(sendMsg.szGetAccountID) );
	memcpy( sendMsg.szGetCharName, pRecvMsg->szGetCharName, sizeof(sendMsg.szGetCharName) );
	memcpy( sendMsg.szComment, pRecvMsg->szComment, sizeof(sendMsg.szComment) );

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, , TxCode = %s, Comments = %s, IP = %s, ServerUnique = %d, ToCharName = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szGetAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szComment, pRecvMsg->szIP,sendMsg.siGetServerUnique,sendMsg.szGetCharName
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Gift Item_Global", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::ItemMallBuyItem_Global()
{
	// 받은 패킷
	sDBRequest_ItemMall_Buyitem_Global *pRecvMsg = (sDBRequest_ItemMall_Buyitem_Global *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Buyitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_BUYITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	long siRealMoney	= 0;
	long siBonusMoney	= 0;
	long siEventMoney	= 0;
	SI32 siResult		= -99;
	long siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	long siEventPrice	= 0;
	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siEventPrice,			sizeof(siEventPrice) );
			
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

			if (siCheckBuyPrice != 1)
			{
				return;
			}
	}

	bCheck = ItemMallIPGProcess(pRecvMsg->szMyAccountID, &siTotalPrice, &siRealMoney, &siBonusMoney, &siEventMoney, 
		szTxCode, pRecvMsg->siProductKey, pRecvMsg->szItemName, pRecvMsg->szIP, pRecvMsg->siProductNum);

	if (bCheck == true)
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallBuyItemGlobal" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &siTotalPrice, sizeof(pRecvMsg->siProductPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siRealMoney, sizeof(siRealMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, sizeof(siBonusMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siEventMoney, sizeof(siEventMoney) );
		m_odbc.SetParam( SQL_VARCHAR, szTxCode, sizeof(szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP, sizeof(pRecvMsg->szIP) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siResult, 0 );
		END_FETCHDATA()

			sendMsg.siCash = siRealMoney + siBonusMoney;
		sendMsg.siEventCash = siEventMoney;
	}
	else
	{
		siResult = -97;
	}


	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;

	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, TxCode = %s, IP = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szMyAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szIP
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Buy Item_Global", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::ItemMallMyCashInfo_Global()
{
	// 받은 패킷
	SDBRequest_Get_MyCash_Info_Global *pRecvMsg = (SDBRequest_Get_MyCash_Info_Global *)m_pPacket;

	// 보낼 패킷
	SDBResponse_Get_MyCash_Info sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_GET_MYCASH_INFO;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	long siRealMoney	= 0;
	long siBonusMoney	= 0;
	long siEventMoney	= 0;
	long siEtcMoney		= 0;

	bool bCheck			= false;

	bCheck = ItemMallIPGCashInfo(pRecvMsg->szMyAccountID, &siRealMoney, &siBonusMoney, &siEventMoney );

	if (bCheck)
	{
		sendMsg.siCash = siRealMoney + siBonusMoney;
		sendMsg.siEventCash = siEventMoney;

		sendMsg.siResult = 1;
	}
	else
	{
		sendMsg.siResult = -1;
	}

	// send
	SendPacket( (BYTE *)&sendMsg );
}

void DBGameProtocol::ItemMallGetItem_Global()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem_Global *pRecvMsg = (sDBRequest_ItemMallGetItem_Global *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bPossession = pRecvMsg->bPossession; 
	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItemGlobal" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siItemID, sizeof(pRecvMsg->siItemID) );
		SetItemParam( &pRecvMsg->clItem );
		m_odbc.SetParam( SQL_BIT, &pRecvMsg->bCreateSID, sizeof(pRecvMsg->bCreateSID) );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( &sendMsg.siPersonID, 0 );
		m_odbc.GetData( &sendMsg.siInvPos, 0 );
		m_odbc.GetData( &sendMsg.siItemID, 0 );
		GetItemData( &sendMsg.clItem );
		m_odbc.GetData( &sendMsg.bPossession, 0 );
	END_FETCHDATA()

	// send
	SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "성공 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}

bool DBGameProtocol::ItemMallIPGProcess(char *accountid, long *price, long *realmoney, long *bonusmoney, long *eventmoney, char *txcode, SI32 ProductKey, char *ProductName, char *UserIP, SI32 ProductNum)
{
	long siEtcMoney			= 0;
	long siLeftMoney		= *price;
	long siUseRealMoney		= 0;
	long siUseBonusMoney	= 0;
	long siUseEventMoney	= 0;

	SI32 siRet				= -1;

	char szCode[50]			= "" ;

	if( _tcscmp(g_szServiceMode, "DEBUG") == 0 ||
		_tcscmp(g_szServiceMode, "TEST") == 0 )
	{
		return true;
	}

	char	szBillServer[128];
	sprintf(szBillServer, "%s:%s;%s:%s", szServerIP, szServerPort, szServerIP, szServerPort);

	siRet = BillInterfaces::GetUserBalance(
		szBillServer, 
		accountid, 
		realmoney, 
		bonusmoney, 
		eventmoney);

	// 잔액조회 성공
	if (siRet != 0)
	{
		return false;
	}

	// 유가+무가 총합이 구매액보다 적으면 실패
	if(*price > (*realmoney + *bonusmoney) )
		return false;

	char szProductKey[128];
	sprintf(szProductKey, "%d", ProductKey);

	sprintf(szBillServer, "%s:%s;%s:%s", szServerIP, szServerPort, szServerIP, szServerPort);

	siRet = BillInterfaces::ChargeItem
		(
		szBillServer,		// [IN]
		accountid,			// [IN]
		szProductKey,		// [IN]
		ProductName,		// [IN] 
		UserIP,				// [IN] UserIP (수정 : PCK - "111.111.111.111"로 되어있는것을 szUserIP로 변경 (08.12.23)
		*price,				// [IN]
		1,					// [IN] ItemPiece는 1로 고정
		ProductNum,			// [IN] 구매할 아이템개수
		1,					// [IN] 1:일반구매, 2:선물
		1,					// [IN] 아이템 구매 CP(1:군주,2:아틀란티카)

		&siUseRealMoney,	// [OUT] 구매후 Real 캐시 잔액
		&siUseBonusMoney,	// [OUT] 구매후 Bonus 캐시 잔액
		&siUseEventMoney,	// [OUT] 구매후 Mileage 잔액
		szCode				// [OUT] 과금번호(19 Bytes) (취소할때 필요함.)
		);

	if (siRet != 0)
		return false;


	*realmoney	= siUseRealMoney;
	*bonusmoney	= siUseBonusMoney;
	*eventmoney	= siUseEventMoney;

	strcpy(txcode,szCode);

	return true;

}

bool DBGameProtocol::ItemMallIPGCashInfo(char *accountid, long *realmoney, long *bonusmoney, long *eventmoney)
{
	SI32 siRet				= -1;
	char	szBillServer[128];
	sprintf(szBillServer, "%s:%s;%s:%s", szServerIP, szServerPort, szServerIP, szServerPort);

	if( _tcscmp(g_szServiceMode, "DEBUG") == 0 ||
		_tcscmp(g_szServiceMode, "TEST") == 0 )
	{
		*realmoney = 2000;
		*bonusmoney = 0;
		*eventmoney = 0;
		return true;
	}

	siRet = BillInterfaces::GetUserBalance(
		szBillServer, 
		accountid, 
		realmoney, 
		bonusmoney, 
		eventmoney);

	// 잔액조회 성공
	if (siRet != 0)
	{
		return false;
	}

	return true;
}

//============================================

void DBGameProtocol::ItemMallMyCashInfo_China()
{
	// 받은 패킷
	SDBRequest_Get_MyCash_Info_China *pRecvMsg = (SDBRequest_Get_MyCash_Info_China *)m_pPacket;

	// 보낼 패킷
	SDBResponse_Get_MyCash_Info sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_GET_MYCASH_INFO;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	// DB Query
	BEGIN_SP( "rsp_ItemMallMyCashGet_China" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siCash, 0 );
		m_odbc.GetData( &sendMsg.siEventCash, 0 );
	END_FETCHDATA()

	sendMsg.siResult = 1;

	// send
	SendPacket( (BYTE *)&sendMsg );
}

void DBGameProtocol::ItemMallGiftItem_China()
{
	// 받은 패킷
	sDBRequest_ItemMall_Giftitem_China *pRecvMsg = (sDBRequest_ItemMall_Giftitem_China *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Giftitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_GIFTITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	SI32 siRealMoney	= 0;
	SI32 siBonusMoney	= 0;
	SI32 siEventMoney	= 0;
	SI32 siResult		= -99;
	SI32 siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice	= 0;
	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siEventPrice,			sizeof(siEventPrice) );
		END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

		if (siCheckBuyPrice != 1)
		{
			return;
		}
	}

	// DB Query
	BEGIN_SP( "rsp_ItemMallGIftItem_China" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szGetAccountID, sizeof(pRecvMsg->szGetAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &siTotalPrice, sizeof(siTotalPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siRealMoney, sizeof(siRealMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, sizeof(siBonusMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siEventMoney, sizeof(siEventMoney) );
		m_odbc.SetParam( SQL_VARCHAR, szTxCode, sizeof(szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szComment, sizeof(pRecvMsg->szComment) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP, sizeof(pRecvMsg->szIP) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szSecondPassWord, sizeof(pRecvMsg->szSecondPassWord) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szGetCharName, sizeof(pRecvMsg->szGetCharName) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &siResult, 0 );
		m_odbc.GetData( &sendMsg.siGetItemPersonID, 0 );
	END_FETCHDATA()

	sendMsg.siCash = siRealMoney + siBonusMoney;
	sendMsg.siEventCash = siEventMoney;

	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;

	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	sendMsg.siGetServerUnique = pRecvMsg->siGetServerUnique;
	sendMsg.siItemImageFont = pRecvMsg->siItemImageFont;
	memcpy( sendMsg.szGetAccountID, pRecvMsg->szGetAccountID, sizeof(sendMsg.szGetAccountID) );
	memcpy( sendMsg.szGetCharName, pRecvMsg->szGetCharName, sizeof(sendMsg.szGetCharName) );
	memcpy( sendMsg.szComment, pRecvMsg->szComment, sizeof(sendMsg.szComment) );

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, , TxCode = %s, Comments = %s, IP = %s, ServerUnique = %d, ToCharName = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szGetAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szComment, pRecvMsg->szIP,sendMsg.siGetServerUnique,sendMsg.szGetCharName
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Gift Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::ItemMallBuyItem_China()
{
	// 받은 패킷
	sDBRequest_ItemMall_Buyitem_China *pRecvMsg = (sDBRequest_ItemMall_Buyitem_China *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Buyitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_BUYITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->siCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	SI32 siRealMoney	= 0;
	SI32 siBonusMoney	= 0;
	SI32 siEventMoney	= 0;
	SI32 siResult		= -99;
	SI32 siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice	= pRecvMsg->siEventPrice   * pRecvMsg->siProductNum;
	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey,		sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice,	sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siEventPrice,		sizeof(pRecvMsg->siEventPrice) );
		END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

		if (siCheckBuyPrice != 1)
		{
			return;
		}
	}

	// DB Query
	BEGIN_SP( "rsp_ItemMallBuyItem_China" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID,		sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey,		sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID,		sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum,		sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &siTotalPrice,				sizeof(siTotalPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siRealMoney,					sizeof(siRealMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siBonusMoney,				sizeof(siBonusMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siEventMoney,				sizeof(siEventMoney) );
		m_odbc.SetParam( SQL_VARCHAR, szTxCode,						sizeof(szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP,				sizeof(pRecvMsg->szIP) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szSecondPassWord,	sizeof(pRecvMsg->szSecondPassWord) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &siResult, 0 );
	END_FETCHDATA()

	sendMsg.siCash = siRealMoney + siBonusMoney;
	sendMsg.siEventCash = siEventMoney;

	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;

	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, TxCode = %s, IP = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szMyAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szIP
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Buy Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::ItemMallGetItem_China()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem_China *pRecvMsg = (sDBRequest_ItemMallGetItem_China *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bPossession = pRecvMsg->bPossession; 
	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItem_China" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siItemID, sizeof(pRecvMsg->siItemID) );
		SetItemParam( &pRecvMsg->clItem );
		m_odbc.SetParam( SQL_BIT, &pRecvMsg->bCreateSID, sizeof(pRecvMsg->bCreateSID) );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( &sendMsg.siPersonID, 0 );
		m_odbc.GetData( &sendMsg.siInvPos, 0 );
		m_odbc.GetData( &sendMsg.siItemID, 0 );
		GetItemData( &sendMsg.clItem );
		m_odbc.GetData( &sendMsg.bPossession, 0 );
	END_FETCHDATA()

		// send
		SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "성공 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}














//KHY - 0304 - 중국 NHNChinaBilling -
void DBGameProtocol::ItemMallMyCashInfo_NHNChina()
{
	// 받은 패킷
	SDBRequest_Get_MyCash_Info_NHNChina *pRecvMsg = (SDBRequest_Get_MyCash_Info_NHNChina *)m_pPacket;

	// 보낼 패킷
	SDBResponse_Get_MyCash_Info sendMsg;


	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_GET_MYCASH_INFO;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	
//KHY - 0304 - 중국 NHNChinaBilling - 잔액조회
		sendMsg.siCash      = 0;
		sendMsg.siEventCash = 0;

	// 실패했을경우에도 0 원으로 보여진다.
	sendMsg.siResult = 1;

	// send
	SendPacket( (BYTE *)&sendMsg );
}

//KHY - 0304 - 중국 NHNChinaBilling - 
void DBGameProtocol::ItemMallBuyItem_NHNChina()
{
	// 받은 패킷
	sDBRequest_ItemMall_Buyitem_NHNChina *pRecvMsg = (sDBRequest_ItemMall_Buyitem_NHNChina *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Buyitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_BUYITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]		= "";
	SI32 siRealMoney		= 0;
	SI32 siBonusMoney		= 0;
	SI32 siEventMoney		= 0;
	SI32 siResult			= -99;
	SI32 siTotalPrice		= pRecvMsg->siProductPrice		* pRecvMsg->siProductNum;
	SI32 siEventPrice		= pRecvMsg->siProductEventPrice * pRecvMsg->siProductNum;
	SI32 siCheckBuyPrice	= 0;
	SI32 siBuySeqNum		= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey,			sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice,		sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductEventPrice,	sizeof(pRecvMsg->siProductEventPrice) );
		END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

		if (siCheckBuyPrice != 1)
		{
			return;
		}
	}
	
	// 주문번호 생성.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMall_BuySeqGet" )
		END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siBuySeqNum, 0 );
		END_FETCHDATA()		
	}

	//char logseq[NHNCHINABILLING_LOGSEQ_SIZE];

	SI32 rVal =	ItemMallProductBuyProcess_NHNChina( pRecvMsg->siServerID, // 서버 ID
 												  pRecvMsg->szMyAccountID ,
  												  pRecvMsg->szName,
												  pRecvMsg->siProductKey , 
												  siBuySeqNum,  // 주문번호
												  pRecvMsg->siProductNum,
												  siTotalPrice ,
												  siEventPrice ,
												  pRecvMsg->szIP,
												  szTxCode
												 );
	if( 1 == rVal )
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallBuyItem_China" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID,	sizeof(pRecvMsg->siPersonID) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey,	sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID,	sizeof(pRecvMsg->szMyAccountID) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum,	sizeof(pRecvMsg->siProductNum) );
			m_odbc.SetParam( SQL_INTEGER, &siTotalPrice,			sizeof(siTotalPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siRealMoney,				sizeof(siRealMoney) );
			m_odbc.SetParam( SQL_INTEGER, &siBonusMoney,			sizeof(siBonusMoney) );
			m_odbc.SetParam( SQL_INTEGER, &siEventMoney,			sizeof(siEventMoney) );
			m_odbc.SetParam( SQL_VARCHAR, szTxCode,					sizeof(szTxCode) );
			m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP,			sizeof(pRecvMsg->szIP) );
			m_odbc.SetParam( SQL_INTEGER, &siBuySeqNum,				sizeof(siBuySeqNum) );
		END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siResult, 0 );
		END_FETCHDATA()



		sendMsg.siCash = siRealMoney + siBonusMoney;
		sendMsg.siEventCash = siEventMoney;

		if(siResult == 0)
			sendMsg.siResult = 1;
		else
			sendMsg.siResult = siResult;

		sendMsg.siPersonID = pRecvMsg->siPersonID;
		sendMsg.siProductKey = pRecvMsg->siProductKey;
		memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
		memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
		sendMsg.siProductNum = pRecvMsg->siProductNum;
		sendMsg.siProductPrice = pRecvMsg->siProductPrice;
	}
	else
	{
		siResult = -97;
	}

	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;



	// 줄어든 잔액을 알아오기 위해 다시한번 가진돈 정보를 빌서버로 요청-----------------------------------------------
	SI64 balance1 = 0;  // 유상 충전액
	SI64 balance2 = 0;  //	  무상 충전액
	SI64 balance3 = 0;  //	  [진성] 중국 아이템몰. 이벤트 골드 잔액.

	BOOL bSuccess = FALSE;

//KHY - 0304 - 중국 NHNChinaBilling - 잔액조회

	// 확인 끝------------------------------------------------------------------------------------------------

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, TxCode = %s, IP = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szMyAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szIP
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Buy Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}


SI32 DBGameProtocol::ItemMallProductBuyProcess_NHNChina(IN  SI32	siServerID,		  // 서버ID
														IN  char*	accountid,		  // 계정 명.
														IN  char*	szName,			  // 캐릭터 명
														IN  SI32	siProductKey,	  // 아이템 코드
														IN  SI32	siBuySeqNum,	  // 주문번호  - 게임사 거래번호
														IN  SI32	siProductNum,	  // 아이템 개수
														IN  SI32	siPrice,          // 거래 금액  - 토탈로 들어온다.
														IN  SI32	siEventPrice,     // 거래 금액  - 토탈로 들어온다.
														IN  char*	szIP,             // Client IP
														OUT char*	logseq
																)
{
	// 잔액 충분 여부확인-------------------------------------------------------------------------------------

	SI64 balance1 = 0;  // 유상 충전액
	SI64 balance2 = 0;  // 무상 충전액
	SI64 balance3 = 0;  // [진성] 중국 아이템몰. 이벤트 골드 잔액.

	BOOL bSuccess = FALSE;

//KHY - 0304 - 중국 NHNChinaBilling - 잔액조회

	// 확인 끝------------------------------------------------------------------------------------------------

	// 구매 시작---------------------------------------------------------------------------------------------

//KHY - 0304 - 중국 NHNChinaBilling - 아이템 구매.

	if( TRUE == bSuccess )
	{
		return 1;
	}

	return -4; // 구매 과정중 실패
	// 구매 끝------------------------------------------------------------------------------------------------
}

					 
void DBGameProtocol::ItemMallGiftItem_NHNChina()
{
	// 받은 패킷
	sDBRequest_ItemMall_Giftitem_NHNChina *pRecvMsg = (sDBRequest_ItemMall_Giftitem_NHNChina *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Giftitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_GIFTITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME]	= "";
	char szTxCode[50]					= "";
	SI32 siRealMoney					= 0;
	SI32 siBonusMoney					= 0;
	SI32 siEventMoney					= 0;
	SI32 siResult						= -99;
	SI32 siTotalPrice					= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice					= pRecvMsg->siProductEventPrice * pRecvMsg->siProductNum;
	SI32 siCheckBuyPrice				= 0;
	SI32 siBuySeqNum					= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey,			sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice,		sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductEventPrice,	sizeof(pRecvMsg->siProductEventPrice) );
		END_SP()

			EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

		if (siCheckBuyPrice != 1)
		{
			return;
		}
	}

	// 주문번호 생성.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMall_BuySeqGet" )
		END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siBuySeqNum, 0 );
		END_FETCHDATA()		
	}

	//char logseq[NHNCHINABILLING_LOGSEQ_SIZE];

	SI32 rVal =	ItemMallProductBuyProcess_NHNChina( pRecvMsg->siServerID, // 서버 ID
 												  	pRecvMsg->szMyAccountID ,
  												  	pRecvMsg->szName,
												  	pRecvMsg->siProductKey , 
												  	siBuySeqNum,  // 주문번호
												  	pRecvMsg->siProductNum,
												  	siTotalPrice ,
												  	siEventPrice ,
												  	pRecvMsg->szIP,
												  	szTxCode
												 );

	if (1 == rVal)
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallGiftItem_China" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID,	sizeof(pRecvMsg->siPersonID) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey,	sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID,	sizeof(pRecvMsg->szMyAccountID) );
			m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szGetAccountID, sizeof(pRecvMsg->szGetAccountID) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum,	sizeof(pRecvMsg->siProductNum) );
			m_odbc.SetParam( SQL_INTEGER, &siTotalPrice,			sizeof(siTotalPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siRealMoney,				sizeof(siRealMoney) );
			m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, 			sizeof(siBonusMoney) );
			m_odbc.SetParam( SQL_INTEGER, &siEventMoney, 			sizeof(siEventMoney) );
			m_odbc.SetParam( SQL_VARCHAR, szTxCode,					sizeof(szTxCode) );
			m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szComment,		sizeof(pRecvMsg->szComment) );
			m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP,			sizeof(pRecvMsg->szIP) );
			m_odbc.SetParam( SQL_INTEGER, &siBuySeqNum,				sizeof(siBuySeqNum) );
		END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
			m_odbc.GetData( &siResult, 0 );
		END_FETCHDATA()

		sendMsg.siCash = siRealMoney + siBonusMoney;
		sendMsg.siEventCash = siEventMoney;

		if(siResult == 0)
			sendMsg.siResult = 1;
		else
			sendMsg.siResult = siResult;
		// 프로시져 성공했다면 sendMsg.siResult 에 값 대입
	}
	else
	{
		siResult = -97;
	}


	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;


	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	sendMsg.siGetServerUnique = pRecvMsg->siGetServerUnique;
	sendMsg.siItemImageFont = pRecvMsg->siItemImageFont;
	memcpy( sendMsg.szGetAccountID, pRecvMsg->szGetAccountID, sizeof(sendMsg.szGetAccountID) );
	memcpy( sendMsg.szGetCharName, pRecvMsg->szGetCharName, sizeof(sendMsg.szGetCharName) );
	memcpy( sendMsg.szComment, pRecvMsg->szComment, sizeof(sendMsg.szComment) );


	// 줄어든 잔액을 알아오기 위해 다시한번 가진돈 정보를 빌서버로 요청-----------------------------------------------
	SI64 balance1 = 0;  // 유상 충전액
	SI64 balance2 = 0;  // 무상 충전액
	SI64 balance3 = 0;  // [진성] 중국 아이템몰. 이벤트 골드 잔액.

//KHY - 0304 - 중국 NHNChinaBilling - 잔액조회

	// 확인 끝------------------------------------------------------------------------------------------------

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, , TxCode = %s, Comments = %s, IP = %s, ServerUnique = %d, ToCharName = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szGetAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szComment, pRecvMsg->szIP,sendMsg.siGetServerUnique,sendMsg.szGetCharName
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Gift Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

void DBGameProtocol::ItemMallGetItem_NHNChina()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem_NHNChina *pRecvMsg = (sDBRequest_ItemMallGetItem_NHNChina *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bPossession = pRecvMsg->bPossession; 
	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItem_China" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siItemID, sizeof(pRecvMsg->siItemID) );
		SetItemParam( &pRecvMsg->clItem );
		m_odbc.SetParam( SQL_BIT, &pRecvMsg->bCreateSID, sizeof(pRecvMsg->bCreateSID) );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( &sendMsg.siPersonID, 0 );
		m_odbc.GetData( &sendMsg.siInvPos, 0 );
		m_odbc.GetData( &sendMsg.siItemID, 0 );
		GetItemData( &sendMsg.clItem );
		m_odbc.GetData( &sendMsg.bPossession, 0 );
	END_FETCHDATA()

	// send
	SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "성공 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}









void DBGameProtocol::ItemMallGetItem_Korea()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem_Korea *pRecvMsg = (sDBRequest_ItemMallGetItem_Korea *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bPossession = pRecvMsg->bPossession; 
	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItem_Special" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siItemID, sizeof(pRecvMsg->siItemID) );
		SetItemParam( &pRecvMsg->clItem );
		m_odbc.SetParam( SQL_BIT, &pRecvMsg->bCreateSID, sizeof(pRecvMsg->bCreateSID) );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( &sendMsg.siPersonID, 0 );
		m_odbc.GetData( &sendMsg.siInvPos, 0 );
		m_odbc.GetData( &sendMsg.siItemID, 0 );
		GetItemData( &sendMsg.clItem );
		m_odbc.GetData( &sendMsg.bPossession, 0 );
	END_FETCHDATA()

	// send
	SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "성공 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}

void DBGameProtocol::ItemMallGetItem_USA()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem_USA *pRecvMsg = (sDBRequest_ItemMallGetItem_USA *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bPossession = pRecvMsg->bPossession; 
	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItem_USA" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siItemID, sizeof(pRecvMsg->siItemID) );
		SetItemParam( &pRecvMsg->clItem );
		m_odbc.SetParam( SQL_BIT, &pRecvMsg->bCreateSID, sizeof(pRecvMsg->bCreateSID) );
		m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
		m_odbc.GetData( &sendMsg.siPersonID, 0 );
		m_odbc.GetData( &sendMsg.siInvPos, 0 );
		m_odbc.GetData( &sendMsg.siItemID, 0 );
		GetItemData( &sendMsg.clItem );
		m_odbc.GetData( &sendMsg.bPossession, 0 );
	END_FETCHDATA()

	// send
	SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "성공 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}

void DBGameProtocol::ItemMallBuyItem_XNoti()
{
	// 받은 패킷
	sDBRequest_ItemMall_Buyitem_ForXNoti *pRecvMsg = (sDBRequest_ItemMall_Buyitem_ForXNoti *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Buyitem_ForXNoti sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_BUYITEM_FORXNOTI;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.siArrayIndex = pRecvMsg->siArrayIndex;
	sendMsg.siIdx = pRecvMsg->siIdx;
	
	SI32	siPersonID = 0;
	SI32	siMoney = 0;
	TCHAR	szIP[20] = { 0, };

	if( pRecvMsg->siServiceArea == ConstServiceArea_Korea )
	{
		BEGIN_SP( "rsp_ItemMallBuyItem_Special" )
	}
	else if ( pRecvMsg->siServiceArea == ConstServiceArea_USA )
	{
		BEGIN_SP( "rsp_ItemMallBuyItem_USA" )
	}
		m_odbc.SetParam( SQL_INTEGER, &siPersonID, sizeof(siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siMoney, sizeof(siMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siMoney, sizeof(siMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siMoney, sizeof(siMoney) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szTxCode, sizeof(pRecvMsg->szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, szIP, sizeof(szIP) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
	END_FETCHDATA()

	if(sendMsg.siResult == 0)
		sendMsg.siResult = 1;

	// send
	SendPacket( (BYTE *)&sendMsg );

	//char log[512] = "";
	//sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, , TxCode = %s, Comments = %s, IP = %s, ServerUnique = %d, ToCharName = %s"
	//	, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szGetAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
	//	, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szComment, pRecvMsg->szIP,sendMsg.siGetServerUnique,sendMsg.szGetCharName
	//	);
	//sDBLogMsg_QueryString LogMsg("ItemMall Gift Item", pRecvMsg->siPersonID, NULL, NULL, log);
	//SendLogMsg((sPacketHeader *)&LogMsg);

}

void DBGameProtocol::ItemMallGiftItem_XNoti()
{
	// 받은 패킷
	sDBRequest_ItemMall_Giftitem_ForXNoti *pRecvMsg = (sDBRequest_ItemMall_Giftitem_ForXNoti *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Giftitem_ForXNoti sendMsg;
	
	//[진성] 선물하기. 웹에서 선물받은 정보들을 세팅. => 2008-7-24
	sendMsg.siProductKey    =	pRecvMsg->siProductKey; 
	sendMsg.siProductNum	=	pRecvMsg->siProductNum;
	sendMsg.siProductPrice	=	pRecvMsg->siProductPrice;
	memcpy(sendMsg.szMyAccountID,  pRecvMsg->szMyAccountID,  sizeof(sendMsg.szMyAccountID));
	memcpy(sendMsg.szGetAccountID, pRecvMsg->szGetAccountID, sizeof(sendMsg.szGetAccountID));
	memcpy(sendMsg.szComment,	   pRecvMsg->szComment,		 sizeof(sendMsg.szComment));
	memcpy(sendMsg.szGetCharName,  pRecvMsg->szGetCharName,  sizeof(sendMsg.szGetCharName));
	memcpy(sendMsg.szSendCharName, pRecvMsg->szSendCharName, sizeof(sendMsg.szSendCharName));
	//-------------------------------------------------------------------------------------------

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_GIFTITEM_FORXNOTI;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.siArrayIndex = pRecvMsg->siArrayIndex;
	sendMsg.siIdx = pRecvMsg->siIdx;

	SI32	siPersonID	= 0;
	SI32	siMoney		= 0;
	TCHAR	szIP[20]	= { 0, };

	// DB Query
	BEGIN_SP( "rsp_ItemMallGIftItem_Special" )
		m_odbc.SetParam( SQL_INTEGER, &siPersonID, sizeof(siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szGetAccountID, sizeof(pRecvMsg->szGetAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siMoney, sizeof(siMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siMoney, sizeof(siMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siMoney, sizeof(siMoney) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szTxCode, sizeof(pRecvMsg->szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szComment, sizeof(pRecvMsg->szComment) );
		m_odbc.SetParam( SQL_VARCHAR, szIP, sizeof(szIP) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
	END_FETCHDATA()

	if(sendMsg.siResult == 0)
		sendMsg.siResult = 1;

	// send
	SendPacket( (BYTE *)&sendMsg );
}

void DBGameProtocol::ItemMall_CancelOrder_XNoti()
{
	// 받은 패킷
	sDBRequest_ItemMall_CancelOrder_XNoti *pRecvMsg = (sDBRequest_ItemMall_CancelOrder_XNoti *)m_pPacket;

	// DB Query
	BEGIN_SP( "rsp_ItemMallBuyOrderCancel" )
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szTxCode, sizeof(pRecvMsg->szTxCode) );
	END_SP()

	EXEC_SQL()
}

void DBGameProtocol::ItemMallGetItem_Taiwan()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem_Taiwan *pRecvMsg = (sDBRequest_ItemMallGetItem_Taiwan *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd	= DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );

	sendMsg.usCharID		= pRecvMsg->usCharID;
	sendMsg.bPossession		= pRecvMsg->bPossession; 

	SI32 siExistence = 0;
	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItem_Taiwan" )
		m_odbc.SetParam( SQL_INTEGER,	&pRecvMsg->siPersonID,	sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_SMALLINT,	&pRecvMsg->siInvPos,	sizeof(pRecvMsg->siInvPos)	 );
		m_odbc.SetParam( SQL_INTEGER,	&pRecvMsg->siItemID,	sizeof(pRecvMsg->siItemID)	 );
		SetItemParam( &pRecvMsg->clItem );
		m_odbc.SetParam( SQL_BIT, &pRecvMsg->bCreateSID, sizeof(pRecvMsg->bCreateSID) );
		m_odbc.SetParam( SQL_TINYINT,	&pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult,		0 );
		m_odbc.GetData( &sendMsg.siPersonID,	0 );
		m_odbc.GetData( &sendMsg.siInvPos,		0 );
		m_odbc.GetData( &sendMsg.siItemID,		0 );
		GetItemData( &sendMsg.clItem );
		m_odbc.GetData( &sendMsg.bPossession,	0 );
	END_FETCHDATA()

		// send
		SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "성공 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}



//	[종호] 독일 빌링 - 현재 Cash 조회
void DBGameProtocol::ItemMallMyCashInfo_Germany()
{
	// 받은 패킷
	SDBRequest_Get_MyCash_Info_Germany *pRecvMsg = (SDBRequest_Get_MyCash_Info_Germany *)m_pPacket;

	// 보낼 패킷
	SDBResponse_Get_MyCash_Info sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_GET_MYCASH_INFO;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	DWORD dwRealMoney	= 0;

	//	PG에게 현재 Cash 잔액을 요청한다.
	BILL_PACK_BALANCE* pBalanceData = GetBalance_Germany(pRecvMsg->siIDNumber, pRecvMsg->szMyAccountID);

	if(pBalanceData != NULL)
	{
		sendMsg.siCash		=	(SI32)pBalanceData->m_nCashRemain;
		sendMsg.siEventCash =	0;
	}

	else
	{
		sendMsg.siCash = 0;
		sendMsg.siEventCash = 0;
	}

	sendMsg.siResult = 1;


	// send
	SendPacket( (BYTE *)&sendMsg );
}



BILL_PACK_BALANCE* DBGameProtocol::GetBalance_Germany(SI32 siAccountNumber, char* accountid)
{
	if( _tcscmp(g_szServiceMode, "DEBUG") == 0 || _tcscmp(g_szServiceMode, "TEST") == 0 )		//	테스트 모드이거나 디버그 모드 인경우
	{
		BILL_PACK_BALANCE TestBalance;
		ZeroMemory(&TestBalance, sizeof(BILL_PACK_BALANCE));

		TestBalance.m_Header.m_RetCode	= 0;
		TestBalance.m_nCashRemain			= 100000;
		TestBalance.m_nUserNo				= siAccountNumber;	
		strncpy(TestBalance.m_szUserID, accountid, strlen(TestBalance.m_szUserID));

		return &TestBalance;
	}

	//	잔액조회
	BILL_PACK_BALANCE* pPcaketBalance = (BILL_PACK_BALANCE*)cBillBalanceManager.ProcessBalance(siAccountNumber, accountid);

	if(pPcaketBalance == NULL || pPcaketBalance->m_Header.m_RetCode != 0)
		return NULL;

	return pPcaketBalance;
}


//	[종호] 독일 빌링 - 아이템 구매
void DBGameProtocol::ItemMallBuyItem_Germany()
{
	// 받은 패킷
	sDBRequest_ItemMall_Buyitem_Germany *pRecvMsg = (sDBRequest_ItemMall_Buyitem_Germany*)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Buyitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_BUYITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	SI32 siRealMoney	= 0;
	SI32 siBonusMoney	= 0;
	SI32 siEventMoney	= 0;
	SI32 siResult		= -99;
	SI32 siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice	= 0;
	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siEventPrice,			sizeof(siEventPrice) );
		END_SP()

		EXEC_SQL()
			BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

			if (siCheckBuyPrice != 1)
			{
				return;
			}
	}

	//	PG에게 구매 요청을 합니다.
	BILL_PACK_BUY* pBuyData = GetBuy_Germany(pRecvMsg->siIDNumber, pRecvMsg->szMyAccountID, pRecvMsg->siProductKey, siTotalPrice, pRecvMsg->szItemName);

	if(pBuyData != NULL)
	{
		siRealMoney = (SI32)pBuyData->m_nCashRemain;								//	구매후 금액
		strncpy(szTxCode, pBuyData->m_szChargeNo, sizeof(pBuyData->m_szChargeNo));	//	PG로부터 받은 구매상품코드

		// DB Query
		BEGIN_SP( "rsp_ItemMallBuyItem_German" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &siTotalPrice, sizeof(pRecvMsg->siProductPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siRealMoney, sizeof(siRealMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, sizeof(siBonusMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siEventMoney, sizeof(siEventMoney) );
		m_odbc.SetParam( SQL_VARCHAR, szTxCode, sizeof(szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP, sizeof(pRecvMsg->szIP) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siResult, 0 );
		END_FETCHDATA()

			sendMsg.siCash = siRealMoney;
		sendMsg.siEventCash = 0;

		if(siResult == 0)
			sendMsg.siResult = 1;
		else
			sendMsg.siResult = siResult;

		sendMsg.siPersonID = pRecvMsg->siPersonID;
		sendMsg.siProductKey = pRecvMsg->siProductKey;
		memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
		memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
		sendMsg.siProductNum = pRecvMsg->siProductNum;
		sendMsg.siProductPrice = pRecvMsg->siProductPrice;
	}
	else
	{
		siResult = -97;
	}

	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;



	// 줄어든 잔액을 알아오기 위해 다시한번 가진돈 정보를 빌서버로 요청

	SI64 siHanCoin = 0;
	SI64 siGiftCard = 0;
	SI64 siInnerEvent = 0;
	SI64 siOuterEvent = 0;
	BOOL bSuccess = FALSE;

	BILL_PACK_BALANCE* pBalanceData = GetBalance_Germany(pRecvMsg->siIDNumber, pRecvMsg->szMyAccountID);

	if(pBalanceData != NULL)
	{
		// 한게임은 Cash정보로 모든것을 통일한다.
		sendMsg.siCash = (SI32)pBalanceData->m_nCashRemain;
		//sendMsg.siEventCash = (SI32)(siInnerEvent + siOuterEvent);
		sendMsg.siEventCash = 0;
		// 돈정보 알아옴 끝
	}
	else
	{
		sendMsg.siCash = 0;
		sendMsg.siEventCash = 0;
	}

	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, TxCode = %s, IP = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szMyAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szIP
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Buy Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}

BILL_PACK_BUY* DBGameProtocol::GetBuy_Germany(SI32 siAccountNumber, TCHAR* accountid, SI32 siProductKey, SI32 siProductPrice, TCHAR* szProductName)
{
	SI32 siRet				= -1;
	char szCode[50]			= "" ;

	if( _tcscmp(g_szServiceMode, "DEBUG") == 0 || _tcscmp(g_szServiceMode, "TEST") == 0 )		//	테스트 모드이거나 디버그 모드 인경우
	{
		BILL_PACK_BUY TestBuy;
		ZeroMemory(&TestBuy, sizeof(BILL_PACK_BUY));

		TestBuy.m_Header.m_RetCode	= 0;
		TestBuy.m_nCashRemain		= 100000;
		TestBuy.m_nUserNo			= siAccountNumber;	

		TestBuy.m_nItemPrice		=	siProductPrice;
		strncpy(TestBuy.m_szUserID,		accountid,		strlen(TestBuy.m_szUserID));
		strncpy(TestBuy.m_szItemName,	szProductName,	strlen(TestBuy.m_szItemName));

		char szProductKey[128];
		sprintf(TestBuy.m_szItemID, "%d", siProductKey);

		return &TestBuy;
	}


	//	잔액조회
	BILL_PACK_BALANCE* pPcaketBalance = (BILL_PACK_BALANCE*)cBillBalanceManager.ProcessBalance(siAccountNumber, accountid);


	if(pPcaketBalance == NULL || pPcaketBalance->m_Header.m_RetCode != 0)		//	조회 실패시
		return NULL;
	else
	{
		if(siProductPrice > (SI32)pPcaketBalance->m_nCashRemain)		//	현재 금액으로 구입할수 있는지 체크
			return NULL;
	}


	char szProductKey[128];
	sprintf(szProductKey, "%d", siProductKey);


	//	구매
	BILL_PACK_BUY* pPacketBuy = (BILL_PACK_BUY*)cBillBalanceManager.ProcessBuyItem(siAccountNumber, accountid, szProductKey, siProductPrice, szProductName);

	if(pPacketBuy == NULL || pPacketBuy->m_Header.m_RetCode != 0)
		return NULL;

	return pPacketBuy;
}


//	독일 Billing 아이템 선물
void DBGameProtocol::ItemMallGiftItem_Germany()
{
	// 받은 패킷
	sDBRequest_ItemMall_Giftitem_Germany *pRecvMsg = (sDBRequest_ItemMall_Giftitem_Germany*)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMall_Giftitem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALL_GIFTITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	bool bCheck = false;
	char szAccountID[MAX_PLAYER_NAME] = "";
	char szTxCode[50]	= "";
	SI32 siRealMoney	= 0;
	SI32 siBonusMoney	= 0;
	SI32 siEventMoney	= 0;
	SI32 siResult		= -99;
	SI32 siTotalPrice	= pRecvMsg->siProductPrice * pRecvMsg->siProductNum;
	SI32 siEventPrice	= 0;
	SI32 siCheckBuyPrice	= 0;

	// 구매금액 확인.
	{
		// DB Query
		BEGIN_SP( "rsp_ItemMallCheckBuyPrice" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductPrice, sizeof(pRecvMsg->siProductPrice) );
			m_odbc.SetParam( SQL_INTEGER, &siEventPrice,			sizeof(siEventPrice) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siCheckBuyPrice, 0 );
		END_FETCHDATA()

			if (siCheckBuyPrice != 1)
			{
				return;
			}
	}

	//	PG에게 아이템 선물 관련 Packet을 요청 합니다.
	BILL_PACK_GIFT* pGiftData = GetGift_Germany(pRecvMsg->siIDNumber, pRecvMsg->szMyAccountID, pRecvMsg->szGetAccountID, pRecvMsg->siProductKey, siTotalPrice, pRecvMsg->szItemName);

	if (pGiftData != NULL)
	{
		siRealMoney = pGiftData->m_nCashRemain;
		strncpy(szTxCode, pGiftData->m_szChargeNo, sizeof(pGiftData->m_szChargeNo));

		// DB Query
		BEGIN_SP( "rsp_ItemMallGIftItem_German" )
			m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductKey, sizeof(pRecvMsg->siProductKey) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szMyAccountID, sizeof(pRecvMsg->szMyAccountID) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szGetAccountID, sizeof(pRecvMsg->szGetAccountID) );
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siProductNum, sizeof(pRecvMsg->siProductNum) );
		m_odbc.SetParam( SQL_INTEGER, &siTotalPrice, sizeof(siTotalPrice) );
		m_odbc.SetParam( SQL_INTEGER, &siRealMoney, sizeof(siRealMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siBonusMoney, sizeof(siBonusMoney) );
		m_odbc.SetParam( SQL_INTEGER, &siEventMoney, sizeof(siEventMoney) );
		m_odbc.SetParam( SQL_VARCHAR, szTxCode, sizeof(szTxCode) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szComment, sizeof(pRecvMsg->szComment) );
		m_odbc.SetParam( SQL_VARCHAR, pRecvMsg->szIP, sizeof(pRecvMsg->szIP) );
		END_SP()

			EXEC_SQL()

			BEGIN_FETCHDATA()
			m_odbc.GetData( &siResult, 0 );
		END_FETCHDATA()

			sendMsg.siCash = siRealMoney + siBonusMoney;
		sendMsg.siEventCash = siEventMoney;

		if(siResult == 0)
			sendMsg.siResult = 1;
		else
			sendMsg.siResult = siResult;
		// 프로시져 성공했다면 sendMsg.siResult 에 값 대입
	}
	else
	{
		siResult = -97;
	}


	if(siResult == 0)
		sendMsg.siResult = 1;
	else
		sendMsg.siResult = siResult;


	sendMsg.siPersonID = pRecvMsg->siPersonID;
	sendMsg.siProductKey = pRecvMsg->siProductKey;
	memcpy( sendMsg.szItemName, pRecvMsg->szItemName, sizeof(sendMsg.szItemName));
	memcpy( sendMsg.szMyAccountID, pRecvMsg->szMyAccountID, sizeof(sendMsg.szMyAccountID) );
	sendMsg.siProductNum = pRecvMsg->siProductNum;
	sendMsg.siProductPrice = pRecvMsg->siProductPrice;

	sendMsg.siGetServerUnique = pRecvMsg->siGetServerUnique;
	sendMsg.siItemImageFont = pRecvMsg->siItemImageFont;
	memcpy( sendMsg.szGetAccountID, pRecvMsg->szGetAccountID, sizeof(sendMsg.szGetAccountID) );
	memcpy( sendMsg.szGetCharName, pRecvMsg->szGetCharName, sizeof(sendMsg.szGetCharName) );
	memcpy( sendMsg.szComment, pRecvMsg->szComment, sizeof(sendMsg.szComment) );


	// 줄어든 잔액을 알아오기 위해 다시한번 가진돈 정보를 빌서버로 요청

	SI64 siHanCoin = 0;
	SI64 siGiftCard = 0;
	SI64 siInnerEvent = 0;
	SI64 siOuterEvent = 0;
	BOOL bSuccess = FALSE;

	BILL_PACK_BALANCE* pBalanceData = GetBalance_Germany(pRecvMsg->siIDNumber, pRecvMsg->szMyAccountID);

	siRealMoney = pBalanceData->m_nCashRemain;


	if(pBalanceData != NULL)
	{
		sendMsg.siCash = siRealMoney;
		sendMsg.siEventCash = 0;
	}
	else
	{
		sendMsg.siCash		= 0;
		sendMsg.siEventCash = 0;
	}


	// send
	SendPacket( (BYTE *)&sendMsg );

	char log[512] = "";
	sprintf(log, "Result = %d, ProductKey = %d, ToAccountID = %s, siTotalPrice = %d, ProductNum = %d, ProductPrice = %d, RealMoney = %d, BonusMoney = %d, EventMoney = %d, , TxCode = %s, Comments = %s, IP = %s, ServerUnique = %d, ToCharName = %s"
		, sendMsg.siResult, pRecvMsg->siProductKey, pRecvMsg->szGetAccountID, siTotalPrice, pRecvMsg->siProductNum, pRecvMsg->siProductPrice
		, siRealMoney, siBonusMoney, siEventMoney, szTxCode, pRecvMsg->szComment, pRecvMsg->szIP,sendMsg.siGetServerUnique,sendMsg.szGetCharName
		);
	sDBLogMsg_QueryString LogMsg("ItemMall Gift Item", pRecvMsg->siPersonID, NULL, NULL, log);
	SendLogMsg((sPacketHeader *)&LogMsg);
}



BILL_PACK_GIFT* DBGameProtocol::GetGift_Germany(SI32 siAccountNumber, TCHAR* accountid, TCHAR* Recvaccountid, SI32 siProductKey, SI32 siProductPrice, TCHAR* szProductName)
{
	SI32 siRet				= -1;
	char szCode[50]			= "" ;

	SI32 siPrice			= siProductPrice;

	if( _tcscmp(g_szServiceMode, "DEBUG") == 0 || _tcscmp(g_szServiceMode, "TEST") == 0 )		//	테스트 모드이거나 디버그 모드 인경우
	{
		BILL_PACK_GIFT TestGift;
		ZeroMemory(&TestGift, sizeof(BILL_PACK_GIFT));

		TestGift.m_Header.m_RetCode	= 0;
		TestGift.m_nCashRemain		= 100000;
		TestGift.m_nUserNo			= siAccountNumber;	

		TestGift.m_nItemPrice		=	siProductPrice;
		strncpy(TestGift.m_szUserID,		accountid,		strlen(TestGift.m_szUserID));
		strncpy(TestGift.m_szReceiveUserID, Recvaccountid,	strlen(TestGift.m_szReceiveUserID));
		strncpy(TestGift.m_szItemName,		szProductName,	strlen(TestGift.m_szItemName));

		char szProductKey[128];
		sprintf(TestGift.m_szItemID, "%d", siProductKey);

		return &TestGift;
	}

	//	잔액조회
	BILL_PACK_BALANCE* pPacketBalance = (BILL_PACK_BALANCE*)cBillBalanceManager.ProcessBalance(siAccountNumber, accountid);

	if(pPacketBalance == NULL || pPacketBalance->m_Header.m_RetCode != 0)
		return NULL;

	char szProductKey[128];
	sprintf(szProductKey, "%d", siProductKey);


	//	구매
	BILL_PACK_GIFT* pPacketGift = (BILL_PACK_GIFT*)cBillBalanceManager.ProcessGiftItem(siAccountNumber, accountid, Recvaccountid, szProductKey, siProductPrice, szProductName);

	if(pPacketGift == NULL || pPacketGift->m_Header.m_RetCode != 0)
		return NULL;

	return pPacketGift;
}

void DBGameProtocol::ItemMallGetItem_Germany()
{
	// 받은 패킷
	sDBRequest_ItemMallGetItem_Germany *pRecvMsg = (sDBRequest_ItemMallGetItem_Germany *)m_pPacket;

	// 보낼 패킷
	sDBResponse_ItemMallGetItem sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_ITEMMALLGETITEM;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;
	sendMsg.bPossession = pRecvMsg->bPossession; 
	SI32 siExistence = 0;

	// DB Query
	BEGIN_SP( "rsp_ItemMallGetItem_German" )
		m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
	m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
	m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siItemID, sizeof(pRecvMsg->siItemID) );
	SetItemParam( &pRecvMsg->clItem );
	m_odbc.SetParam( SQL_BIT, &pRecvMsg->bCreateSID, sizeof(pRecvMsg->bCreateSID) );
	m_odbc.SetParam( SQL_TINYINT, &pRecvMsg->bPossession, sizeof(pRecvMsg->bPossession) );
	END_SP()

		EXEC_SQL()

		BEGIN_FETCHDATA()
		m_odbc.GetData( &sendMsg.siResult, 0 );
	m_odbc.GetData( &sendMsg.siPersonID, 0 );
	m_odbc.GetData( &sendMsg.siInvPos, 0 );
	m_odbc.GetData( &sendMsg.siItemID, 0 );
	GetItemData( &sendMsg.clItem );
	m_odbc.GetData( &sendMsg.bPossession, 0 );
	END_FETCHDATA()

		// send
		SendPacket( (BYTE *)&sendMsg );

	// 로그 작성
	// 수령 수량 오버시 => (-1) 수령 아이템정보가 없을 경우 => 404
	if(sendMsg.siResult == 1)
	{
		char log[512] = "";
		sprintf(log, "성공 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d, bPossession = %d, UseDate = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum, sendMsg.bPossession, sendMsg.clItem.uiDateUseDay
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == -1)
	{
		char log[512] = "";
		sprintf(log, "수량부족 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
	else if(sendMsg.siResult == 404)
	{
		char log[512] = "";
		sprintf(log, "구매아이템없음 : item_seq = %d, InvPos = %d, Amount = %d, BeforeItemNum = %d, AfterItemAmount = %d"
			, sendMsg.siItemID, sendMsg.siInvPos, pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum - pRecvMsg->clItem.siItemNum, sendMsg.clItem.siItemNum
			);
		sDBLogMsg_QueryString LogMsg("ItemMall Get Item", sendMsg.siPersonID, NULL, sendMsg.clItem.siUnique, log);
		SendLogMsg((sPacketHeader *)&LogMsg);
	}
}

void DBGameProtocol::Warp_TargetWorld()
{
	// 받은 패킷
	sDBRequest_Warp_TargetWorld *pRecvMsg = (sDBRequest_Warp_TargetWorld *)m_pPacket;

	// 보낼 패킷
	sDBResponse_TargetWorld sendMsg;

	sendMsg.packetHeader.usCmd = DBMSG_RESPONSE_WARP_TARGETWORLD;
	sendMsg.packetHeader.usSize = sizeof( sendMsg );
	sendMsg.usCharID = pRecvMsg->usCharID;

	// DB Query
	BEGIN_SP( "rsp_warp_TargetWorld" )
	m_odbc.SetParam( SQL_INTEGER, &pRecvMsg->siPersonID, sizeof(pRecvMsg->siPersonID) );
	m_odbc.SetParam( SQL_SMALLINT, &pRecvMsg->siInvPos, sizeof(pRecvMsg->siInvPos) );
	SetItemParam( &pRecvMsg->clItem );
	END_SP()

	EXEC_SQL()

	BEGIN_FETCHDATA()
	m_odbc.GetData( &sendMsg.siResult, 0 );
	m_odbc.GetData( &sendMsg.siPersonID, 0 );
	m_odbc.GetData( &sendMsg.siInvPos, 0 );
	GetItemData( &sendMsg.clItem );
	END_FETCHDATA()

	// send
	SendPacket( (BYTE *)&sendMsg );

	// 여기는 로그 
	/*char log[512] = "";
	sprintf(log, "Type = %d, Using = %d, DataVary = %d, InvPos = %d"
		, pRecvMsg->siType, pRecvMsg->bUsing, pRecvMsg->siDateVary, pRecvMsg->siInvPos
		);
	sDBLogMsg_QueryString LogMsg("Ticket Service", pRecvMsg->siPersonID, NULL, pRecvMsg->clItem.siUnique, log);
	SendLogMsg((sPacketHeader *)&LogMsg);*/
}

