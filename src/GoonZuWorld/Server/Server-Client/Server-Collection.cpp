#include "../Server/Server.h"
#include "Char/CharManager/CharManager.h"
#include "../../../DBManager/GameDBManager_World/DBMsg-Collection.h"
#include "../../../DBManager/GameDBManager_World/DBMsg-Item.h"
#include "../../CommonLogic/Msg/MsgType-Collection.h"

void cltServer::DoMsg_GAMEMSG_REQUEST_COLLECTION_INFO(cltMsg* pclMsg, SI32 id)
{
	if (!pclCM->IsValidID(id) || !IsPC(id)) return;
	cltCharServer* pclCh = pclCM->GetCharServer(id);
	if (!pclCh || !pclCollectionManager) return;

	SI32 entryCount = pclCollectionManager->GetEntryCount();
	SI32 personid = pclCh->pclCI->GetPersonID();
	for (SI32 i = 0; i < entryCount; ++i)
	{
		const cltCollectionEntry* pEntry = pclCollectionManager->GetEntryByArrayIndex(i);
		if (!pEntry || pEntry->siAtb == COLLECTION_ATB_ONLY_ITEM) continue;
		if (pclCh->clCollectionInfo.IsRegistered(pEntry->siType, pEntry->siIndex)) continue;

		SI32 consumePos = -1;
		if (pclCollectionManager->CheckCollectibleOnChar(pclCh, pEntry, &consumePos) == 1 && consumePos < 0)
		{
			pclCh->clCollectionInfo.SetRegistered(pEntry->siType, pEntry->siIndex, true);
			sDBRequest_CollectionRegister dbReg(id, personid, pEntry->siType, pEntry->siIndex);
			SendDBMsg(DBSELECT_SUB, (sPacketHeader*)&dbReg);
		}
	}

	cltGameMsgResponse_CollectionInfo sendMsg;
	sendMsg.clInfo.Set(&pclCh->clCollectionInfo);
	cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_INFO, sizeof(sendMsg), (BYTE*)&sendMsg);
	pclCh->SendNetMsg((sPacketHeader*)&clMsg);
}

void cltServer::DoMsg_GAMEMSG_REQUEST_COLLECTION_REGISTER(cltMsg* pclMsg, SI32 id)
{
	if (!pclCM->IsValidID(id) || !IsPC(id) || !pclCollectionManager) return;
	cltCharServer* pclCh = pclCM->GetCharServer(id);
	if (!pclCh || !pclCh->pclCI) return;

	cltGameMsgRequest_CollectionRegister* pReq = (cltGameMsgRequest_CollectionRegister*)pclMsg->cData;
	const cltCollectionEntry* pEntry = pclCollectionManager->GetEntry(pReq->siType, pReq->siIndex);
	if (!pEntry)
	{
		cltGameMsgResponse_CollectionRegister failMsg(-1, pReq->siType, pReq->siIndex);
		cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_REGISTER, sizeof(failMsg), (BYTE*)&failMsg);
		pclCh->SendNetMsg((sPacketHeader*)&clMsg);
		return;
	}

	if (pclCh->clCollectionInfo.IsRegistered(pEntry->siType, pEntry->siIndex))
	{
		cltGameMsgResponse_CollectionRegister dupMsg(0, pEntry->siType, pEntry->siIndex);
		cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_REGISTER, sizeof(dupMsg), (BYTE*)&dupMsg);
		pclCh->SendNetMsg((sPacketHeader*)&clMsg);
		return;
	}

	SI32 consumePos = -1;
	SI32 status = pclCollectionManager->CheckCollectibleOnChar(pclCh, pEntry, &consumePos);
	if (status <= 0)
	{
		cltGameMsgResponse_CollectionRegister failMsg(-1, pEntry->siType, pEntry->siIndex);
		cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_REGISTER, sizeof(failMsg), (BYTE*)&failMsg);
		pclCh->SendNetMsg((sPacketHeader*)&clMsg);
		return;
	}

	SI32 personid = pclCh->pclCI->GetPersonID();
	if (consumePos >= PERSONITEM_INV0 && consumePos < MAX_ITEM_PER_PERSON)
	{
		cltItem clUseItem;
		clUseItem.Set(&pclCh->pclCI->clCharItem.clItem[consumePos]);
		clUseItem.SetItemNum(1);
		sDBRequest_UseItem dbUse(id, personid, consumePos, &clUseItem, USEITEM_REASON_NONE);
		pclGameDBProcess->SendMsg((sPacketHeader*)&dbUse);
	}

	pclCh->clCollectionInfo.SetRegistered(pEntry->siType, pEntry->siIndex, true);
	sDBRequest_CollectionRegister dbReg(id, personid, pEntry->siType, pEntry->siIndex);
	SendDBMsg(DBSELECT_SUB, (sPacketHeader*)&dbReg);
}

void cltServer::DoMsg_GAMEMSG_REQUEST_COLLECTION_SETTITLE(cltMsg* pclMsg, SI32 id)
{
	if (!pclCM->IsValidID(id) || !IsPC(id) || !pclCollectionManager) return;
	cltCharServer* pclCh = pclCM->GetCharServer(id);
	if (!pclCh || !pclCh->pclCI) return;

	cltGameMsgRequest_CollectionSetTitle* pReq = (cltGameMsgRequest_CollectionSetTitle*)pclMsg->cData;
	if (pReq->siTitleType == -1 && pReq->siTitleIndex == -1)
	{
		sDBRequest_CollectionTitleSet dbSet(id, pclCh->pclCI->GetPersonID(), -1, -1);
		SendDBMsg(DBSELECT_SUB, (sPacketHeader*)&dbSet);
		return;
	}

	const cltCollectionTitle* pTitle = pclCollectionManager->GetTitle(pReq->siTitleType, pReq->siTitleIndex);
	if (!pTitle)
	{
		cltGameMsgResponse_CollectionSetTitle failMsg(-1, pReq->siTitleType, pReq->siTitleIndex);
		cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_SETTITLE, sizeof(failMsg), (BYTE*)&failMsg);
		pclCh->SendNetMsg((sPacketHeader*)&clMsg);
		return;
	}

	bool bAllowed = pclCollectionManager->IsTitleUnlocked(&pclCh->clCollectionInfo, pReq->siTitleType, pReq->siTitleIndex);
	if (!bAllowed && pTitle->siAchievePoint == 0 && pclCh->GetGameMasterLevel() >= BASIC_PLAYERMASTER_LEVEL)
		bAllowed = true;

	if (!bAllowed)
	{
		cltGameMsgResponse_CollectionSetTitle failMsg(-1, pReq->siTitleType, pReq->siTitleIndex);
		cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_SETTITLE, sizeof(failMsg), (BYTE*)&failMsg);
		pclCh->SendNetMsg((sPacketHeader*)&clMsg);
		return;
	}

	sDBRequest_CollectionTitleSet dbSet(id, pclCh->pclCI->GetPersonID(), pReq->siTitleType, pReq->siTitleIndex);
	SendDBMsg(DBSELECT_SUB, (sPacketHeader*)&dbSet);
}

void cltServer::DoMsg_DBMSG_RESPONSE_COLLECTION_LOAD(sPacketHeader* pPacket)
{
	sDBResponse_CollectionLoad* pMsg = (sDBResponse_CollectionLoad*)pPacket;
	if (!pMsg || pMsg->siResult != 1) return;

	SI32 id = pclCM->GetIDFromPersonID(pMsg->siPersonID);
	if (!pclCM->IsValidID(id) || !IsPC(id)) return;
	cltCharServer* pclCh = pclCM->GetCharServer(id);
	if (!pclCh) return;

	memcpy(pclCh->clCollectionInfo.byBits, pMsg->byBits, sizeof(pclCh->clCollectionInfo.byBits));
	pclCh->clCollectionInfo.siEquipTitleType = pMsg->siEquipTitleType;
	pclCh->clCollectionInfo.siEquipTitleIndex = pMsg->siEquipTitleIndex;
	pclCh->ParametaBoxAction();

	cltGameMsgResponse_CollectionInfo sendMsg;
	sendMsg.clInfo.Set(&pclCh->clCollectionInfo);
	cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_INFO, sizeof(sendMsg), (BYTE*)&sendMsg);
	pclCh->SendNetMsg((sPacketHeader*)&clMsg);

	if (pclCh->clCollectionInfo.siEquipTitleType >= 0)
	{
		cltGameMsgResponse_CollectionTitleBroadcast bc(
			pclCh->GetCharUnique(),
			pclCh->clCollectionInfo.siEquipTitleType,
			pclCh->clCollectionInfo.siEquipTitleIndex);
		cltMsg bcMsg(GAMEMSG_RESPONSE_COLLECTION_TITLE_BROADCAST, sizeof(bc), (BYTE*)&bc);
		pclCh->SendNeighbourMsg(&bcMsg, true);
	}
}

void cltServer::DoMsg_DBMSG_RESPONSE_COLLECTION_REGISTER(sPacketHeader* pPacket)
{
	sDBResponse_CollectionRegister* pMsg = (sDBResponse_CollectionRegister*)pPacket;
	if (!pMsg) return;

	SI32 id = pclCM->GetIDFromPersonID(pMsg->siPersonID);
	if (!pclCM->IsValidID(id) || !IsPC(id)) return;
	cltCharServer* pclCh = pclCM->GetCharServer(id);
	if (!pclCh) return;

	pclCh->clCollectionInfo.SetRegistered(pMsg->siType, pMsg->siIndex, true);
	pclCh->ParametaBoxAction();

	cltGameMsgResponse_CollectionRegister resMsg((SI16)pMsg->siResult, pMsg->siType, pMsg->siIndex);
	cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_REGISTER, sizeof(resMsg), (BYTE*)&resMsg);
	pclCh->SendNetMsg((sPacketHeader*)&clMsg);
}

void cltServer::DoMsg_DBMSG_RESPONSE_COLLECTION_SETTITLE(sPacketHeader* pPacket)
{
	sDBResponse_CollectionTitleSet* pMsg = (sDBResponse_CollectionTitleSet*)pPacket;
	if (!pMsg || pMsg->siResult != 1) return;

	SI32 id = pclCM->GetIDFromPersonID(pMsg->siPersonID);
	if (!pclCM->IsValidID(id) || !IsPC(id)) return;
	cltCharServer* pclCh = pclCM->GetCharServer(id);
	if (!pclCh) return;

	pclCh->clCollectionInfo.siEquipTitleType = pMsg->siTitleType;
	pclCh->clCollectionInfo.siEquipTitleIndex = pMsg->siTitleIndex;
	pclCh->ParametaBoxAction();

	cltGameMsgResponse_CollectionSetTitle resMsg((SI16)pMsg->siResult, pMsg->siTitleType, pMsg->siTitleIndex);
	cltMsg clMsg(GAMEMSG_RESPONSE_COLLECTION_SETTITLE, sizeof(resMsg), (BYTE*)&resMsg);
	pclCh->SendNetMsg((sPacketHeader*)&clMsg);

	cltGameMsgResponse_CollectionTitleBroadcast bc(
		pclCh->GetCharUnique(),
		pMsg->siTitleType,
		pMsg->siTitleIndex);
	cltMsg bcMsg(GAMEMSG_RESPONSE_COLLECTION_TITLE_BROADCAST, sizeof(bc), (BYTE*)&bc);
	pclCh->SendNeighbourMsg(&bcMsg, true);
}
