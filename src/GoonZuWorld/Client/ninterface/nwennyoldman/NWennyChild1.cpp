#include "client.h"

#include "NWennyChild1.h"
#include "NWennyOldMan.h"

#include "../../InterfaceMgr/Interface/Button.h"
#include "../../InterfaceMgr/Interface/ListView.h"
#include "../../InterfaceMgr/Interface/Edit.h"

#include "../../InterfaceMgr/InterfaceMgr.h"
#include "../../InterfaceMgr/InterfaceImgMgr/InterfaceImgMgr.h"
#include "../../InterfaceMgr/InterfaceFile.h"
#include "Char\CharManager\CharManager.h"

#include "../../../CommonLogic/MsgType-Item.h"
#include "../../../CommonLogic/MsgType.h"
#include "../../../CommonLogic/CommonLogic.h"


extern cltCommonLogic* pclClient;

//CNWennyOldManUpgradeItem::CNWennyOldManUpgradeItem()
//{
//
//CNWennyOldManUpgradeItem::~CNWennyOldManUpgradeItem()
//{	
//	SAFE_DELETE(m_pNWennyUpgradeListview);
//	SAFE_DELETE(m_pNWennyUpgradeButton1);
//	SAFE_DELETE(m_pNWennyUpgradeButton2);
//
//}
//
//
//void CNWennyOldManUpgradeItem::Create(CControllerMgr *pParent)
//{
//	    CInterfaceFile file;
//		file.LoadFile(TEXT("NInterface/Data/NWennyMan/DLG_NWennyChild1.ddf"));		
//		file.CreateChildDialog( this, NWENNYMANCHILD1_DLG, TEXT("dialog_NWennyChild1"),StaticNWennyOldManUpgradeItemProc, pParent);
//
//		m_pNWennyUpgradeListview = new CListView(this);
//		m_pNWennyUpgradeButton1 = new CButton(this);
//		m_pNWennyUpgradeButton2 = new CButton(this);
//
//
//	
//}
//void CNWennyOldManUpgradeItem::Show()
//{
//
//void CNWennyOldManUpgradeItem::Hide()
//{
//
//
//void CALLBACK CNWennyOldManUpgradeItem::StaticNWennyOldManUpgradeItemProc(CControllerMgr *pControllerMgr, UINT nEvent, int nControlID, CControllerObj *pControl)
//{
//	
//
//void CALLBACK CNWennyOldManUpgradeItem::NWennyOldManUpgradeItemProc(UINT nEvent, int nControlID, CControllerObj* pControl )
//{
//
//	//Action();
//	//SetTimerOnOff( false );
//	cltClient *pclclient = (cltClient*)pclClient;    
//	
//	switch( nControlID )
//	{
//	case NWENNYMANCHILD1_LISTVIEW:
//		{			
//			switch(nEvent)	
//			{
//			case EVENT_LISTVIEW_LBUTTONDOWN:
//				{
//
//		
//
//
//		}
//		break;
//	case NWENNYMANCHILD1_BUTTON1:		
//		{		
//			switch(nEvent)	
//				{			
//				case EVENT_BUTTON_CLICKED:
//					{
//									
//						if ( m_siSelectIndex < 0 )
//						{
//							TCHAR* pTitle = GetTxtFromMgr(1898);
//							TCHAR* pText = GetTxtFromMgr(1899);
//
//							pclclient->m_pDialog[ NOTIFYMSG_DLG ]->SetText( pTitle, pText );
//							break;
//						}
//						
//						if ( ! pclClient->pclItemManager->CanTune(&m_clUserItem[ m_siSelectIndex ] ) )
//						{
//							TCHAR* pTitle = GetTxtFromMgr(1900);
//							TCHAR* pText = GetTxtFromMgr(1901);
//
//							pclclient->m_pDialog[ NOTIFYMSG_DLG ]->SetText( pTitle, pText );
//							break;
//						}
//						
//						if ( pclClient->pclCM->CR[1]->pclCI->clCharItem.GetItemNum(ITEMUNIQUE(24005)) <= 0 )
//						{
//							TCHAR* pTitle = GetTxtFromMgr(1902);
//							TCHAR* pText = GetTxtFromMgr(1903);
//
//							pclclient->m_pDialog[ NOTIFYMSG_DLG ]->SetText( pTitle, pText );
//							break;
//						}
//
//						TCHAR* pTitle = GetTxtFromMgr(1904);
//						TCHAR* pText = GetTxtFromMgr(1905);
//						stMsgBox MsgBox;
//
//						CControllerMgr *pParent = NULL;
//						pParent = this->GetParentDialog();
//						
//							
//					
//
//						/*
//						if (  MessageBox(NULL, pText, pTitle, MB_ICONQUESTION | MB_YESNO) == IDYES )
//						{
//							cltGameMsgRequest_UpgradeItem clinfo( m_siSelectIndex, m_siVillage );
//							cltMsg clMsg(GAMEMSG_REQUEST_UPGRADEITEM, sizeof(clinfo), (BYTE*)&clinfo);
//							pclClient->SendMsgToServer((sPacketHeader*)&clMsg);
//						
//
//						}
//						*/
//
//
//               			
//		}
//		break;
//
//	case NWENNYMANCHILD1_BUTTON2:
//		{			
//			switch(nEvent)	
//				{			
//				case EVENT_BUTTON_CLICKED:
//					{		
//
//
//	
//	if(IsChangedInvItem())
//	{
//		LoadUpgradeItemData();
//	}
//
//	
//
//
//	return;
//}
//
//void CNWennyOldManUpgradeItem::Action()
//{
//		
//	if(IsChangedInvItem())
//	{
//		LoadUpgradeItemData();
//	}
//
//
//}
//
//
//void CNWennyOldManUpgradeItem::UpgradeItemSuccess( bool Success )
//{
//	
//	cltClient *pclclient = (cltClient *)pclClient;
//	if ( Success )
//	{
//		TCHAR* pText = GetTxtFromMgr(1919);
//		(((CNWennyOldMan*)pclclient->m_pDialog[ NWENNYMAN_DLG])->m_pNWennyEdit)->SetText(pText);	
//		
//	}
//	else
//	{
//		TCHAR* pText = GetTxtFromMgr(1920);
//		(((CNWennyOldMan*)pclclient->m_pDialog[ NWENNYMAN_DLG])->m_pNWennyEdit)->SetText(pText);	
//		
//	}
//
//
//    
//	if(IsChangedInvItem())
//	{
//		LoadUpgradeItemData();
//	}
//			
//	
//}
//
//
//
//
//void CNWennyOldManUpgradeItem::LoadUpgradeItemData()
//{
//
//	SI32 StartPos=15;   //장착하고 있는 장비 제외하고 말, 사람, 가방에 있는 아이템만 출력 ^^* by tae yang
//
//      
//
//	//cltItem			*m_pInvChildItem;
//    //SI32			m_siSelectIndex;
//	//SI32			m_siVillage;
//	
//		for ( SI32 i = 0; i < MAX_ITEM_PER_PERSON; ++i )
//		{
//			m_clUserItem[ i ].Set( &pclClient->pclCM->CR[id]->pclCI->clCharItem.clItem[ i ] );			
//			if ( m_clUserItem[ i ].siUnique > 0 )
//			{
//				if ( pclClient->pclItemManager->GetItemGImageFileIndexAndFont( m_clUserItem[ i ].siUnique, &GlobalImageIndex, &GlobalImageFont ) )
//				{
//					TCHAR *ItemName = (TCHAR*)pclClient->pclItemManager->GetName( m_clUserItem[ i ].siUnique );
//
//					if ( ItemName )
//					{
//						TCHAR ToolTipMsg[ MAX_TOOLTIP_MSG_SIZE ] = TEXT("");
//						pclClient->pclItemManager->GetExplain( &m_clUserItem[ i ], ToolTipMsg );
//
//						if ( i >= StartPos && i < StartPos + MAX_ITEM_PER_PERSON  && pclClient->pclItemManager->CanTune(&m_clUserItem[ i ] )/*AX_ITEM_PER_INVENTORY*/ )
//						{
//
//							stListViewItemData ListViewItemData;
//							ListViewItemData.Set( GlobalImageIndex, GlobalImageFont, i - StartPos, m_clUserItem[ i ].siItemNum, ItemName, ToolTipMsg );														
//							m_pNWennyUpgradeListview->InsertItem( &ListViewItemData );
//							
//
//	return;
//}
//
//
//
//
//
//BOOL CNWennyOldManUpgradeItem::IsChangedInvItem()
//{
//	for ( int j = PERSONITEM_INV0; j < PERSONITEM_SUMMON1EQUIP0; ++j )
//	{
//		SI32 size = sizeof(cltItem);
//		
//		BYTE* src = (BYTE*)&m_clUserItem[ j ];
//		BYTE* dst = (BYTE*)&pclClient->pclCM->CR[1]->pclCI->clCharItem.clItem[ j ];
//		for(int i = 0;i < size; i++)
//		{
//			if( src[i] != dst[i] )
//			{
//
//	return false;
//}
//
//void CNWennyOldManUpgradeItem::RetMsgBox( bool RetValue, SI16 MsgIndex, BYTE *pData, SI16 DataLen )
//{
//	cltClient *pclclient = (cltClient*)pclClient;
//	
//	switch( MsgIndex )
//	{
//	case 0:
//		{
//			if ( pData == NULL || DataLen < 1 )
//			{
//				return;
//			}
//			if ( RetValue )
//			{
//				//SI32 *m_siSelectIndex= (SI32 *)pData;
//				//SI32 *m_siVillage = (SI32 *)&pData[4];
//
//
//}