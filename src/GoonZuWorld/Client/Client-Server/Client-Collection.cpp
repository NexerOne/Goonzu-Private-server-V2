#include "../Client.h"
#include "../CommonLogic/CommonLogic.h"
#include "../CommonLogic/Msg/MsgType-Collection.h"
#include "../Client/ninterface/NCollection/NCollectionDlg.h"
#include "Char/CharManager/CharManager.h"

void cltClient::DoMsg_GAMEMSG_RESPONSE_COLLECTION_INFO(cltMsg* pclMsg, SI32 id)
{
	cltGameMsgResponse_CollectionInfo* pInfo = (cltGameMsgResponse_CollectionInfo*)pclMsg->cData;
	if (!pInfo || !pclCM->IsValidID(1)) return;

	pclCM->CR[1]->clCollectionInfo.Set(&pInfo->clInfo);
	pclCM->CR[1]->ParametaBoxAction();

	if (m_pDialog[NCOLLECTION_DLG])
		((CNCollectionDlg*)m_pDialog[NCOLLECTION_DLG])->RefreshAll();
	if (m_pDialog[NCOLLECTION_SUB_DLG])
		((CNCollectionSubDlg*)m_pDialog[NCOLLECTION_SUB_DLG])->RefreshList();
	if (m_pDialog[NCOLLECTION_TITLE_DLG])
		((CNCollectionTitleDlg*)m_pDialog[NCOLLECTION_TITLE_DLG])->RefreshList();
}

void cltClient::DoMsg_GAMEMSG_RESPONSE_COLLECTION_REGISTER(cltMsg* pclMsg, SI32 id)
{
	cltGameMsgResponse_CollectionRegister* pInfo = (cltGameMsgResponse_CollectionRegister*)pclMsg->cData;
	if (!pInfo || !pclCM->IsValidID(1)) return;

	if (pInfo->siResult == 1 || pInfo->siResult == 0)
	{
		pclCM->CR[1]->clCollectionInfo.SetRegistered(pInfo->siType, pInfo->siIndex, true);
		pclCM->CR[1]->ParametaBoxAction();

		if (pInfo->siResult == 1 && pclCollectionManager)
		{
			const cltCollectionEntry* pEntry = pclCollectionManager->GetEntry(pInfo->siType, pInfo->siIndex);
			const TCHAR* pszName = (pEntry && pclItemManager && pEntry->siItemUnique > 0)
				? pclItemManager->GetName(pEntry->siItemUnique)
				: NULL;
			TCHAR szExplain[256] = {0,};
			StringCchPrintf(szExplain, 256, TEXT("%s (%s)\r+%d Collection Points  |  Total: %d pts"),
				pszName ? pszName : TEXT("Collection Item"),
				cltCollectionManager::GetCategoryName(pInfo->siType),
				pEntry ? (SI32)pEntry->siPoint : 2,
				pclCM->CR[1]->clCollectionInfo.GetTotalPoint(pclCollectionManager));

			if (m_pDialog[NCOLLECTION_NOTICE_DLG] == NULL)
				CreateInterface(NCOLLECTION_NOTICE_DLG);
			if (m_pDialog[NCOLLECTION_NOTICE_DLG])
				((CNCollectionNoticeDlg*)m_pDialog[NCOLLECTION_NOTICE_DLG])->ShowNotice(
					TEXT("Collection Registered!"),
					szExplain,
					pEntry ? pEntry->siItemUnique : 0,
					pInfo->siType,
					pInfo->siIndex);
		}
	}
	else
	{
		TCHAR* pTitle = GetTxtFromMgr(512);
		if (m_pDialog[NOTIFYMSG_DLG])
			m_pDialog[NOTIFYMSG_DLG]->SetText(pTitle ? pTitle : TEXT("Collection"), TEXT("You do not have the required item or unlocked pet/mount/spirit in your inventory."));
	}

	if (m_pDialog[NCOLLECTION_DLG])
		((CNCollectionDlg*)m_pDialog[NCOLLECTION_DLG])->RefreshAll();
	if (m_pDialog[NCOLLECTION_SUB_DLG])
		((CNCollectionSubDlg*)m_pDialog[NCOLLECTION_SUB_DLG])->RefreshList();
	if (m_pDialog[NCOLLECTION_TITLE_DLG])
		((CNCollectionTitleDlg*)m_pDialog[NCOLLECTION_TITLE_DLG])->RefreshList();
}

void cltClient::DoMsg_GAMEMSG_RESPONSE_COLLECTION_SETTITLE(cltMsg* pclMsg, SI32 id)
{
	cltGameMsgResponse_CollectionSetTitle* pInfo = (cltGameMsgResponse_CollectionSetTitle*)pclMsg->cData;
	if (!pInfo || !pclCM->IsValidID(1)) return;

	if (pInfo->siResult == 1)
	{
		pclCM->CR[1]->clCollectionInfo.siEquipTitleType = pInfo->siTitleType;
		pclCM->CR[1]->clCollectionInfo.siEquipTitleIndex = pInfo->siTitleIndex;
		pclCM->CR[1]->ParametaBoxAction();
	}
	else
	{
		if (m_pDialog[NOTIFYMSG_DLG])
			m_pDialog[NOTIFYMSG_DLG]->SetText(TEXT("Collection Title"), TEXT("Title is locked. Earn more Collection Points first."));
	}

	if (m_pDialog[NCOLLECTION_TITLE_DLG])
		((CNCollectionTitleDlg*)m_pDialog[NCOLLECTION_TITLE_DLG])->RefreshList();
	if (m_pDialog[NCOLLECTION_DLG])
		((CNCollectionDlg*)m_pDialog[NCOLLECTION_DLG])->RefreshAll();
}

void cltClient::DoMsg_GAMEMSG_RESPONSE_COLLECTION_TITLE_BROADCAST(cltMsg* pclMsg, SI32 id)
{
	cltGameMsgResponse_CollectionTitleBroadcast* pInfo = (cltGameMsgResponse_CollectionTitleBroadcast*)pclMsg->cData;
	if (!pInfo || pInfo->siCharUnique <= 0) return;

	SI32 charId = pclCM->GetIDFromCharUnique(pInfo->siCharUnique);
	if (!pclCM->IsValidID(charId)) return;

	pclCM->CR[charId]->clCollectionInfo.siEquipTitleType = pInfo->siTitleType;
	pclCM->CR[charId]->clCollectionInfo.siEquipTitleIndex = pInfo->siTitleIndex;
}
