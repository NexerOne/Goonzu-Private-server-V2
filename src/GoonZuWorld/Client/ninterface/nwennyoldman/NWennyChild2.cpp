#include "client.h"


#include "NWennyOldMan.h"
#include "NWennyChild2.h"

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


//CNWennyOldManPerformanceUpgradeItem::CNWennyOldManPerformanceUpgradeItem()
//{
//
//
//
//CNWennyOldManPerformanceUpgradeItem::~CNWennyOldManPerformanceUpgradeItem()
//{	
//
//
//
//
//void CNWennyOldManPerformanceUpgradeItem::Create(CControllerMgr *pParent)
//{
//	SetActionTimer(200);
//	if(!IsCreate())
//	{  	
//		CInterfaceFile file2;
//		file2.LoadFile(TEXT("NInterface/Data/NWennyMan/DLG_NWennyChild2.ddf"));
//		file2.CreateChildDialog( this, NWENNYMANCHILD2_DLG, TEXT("dialog_NWennyChild2"), StaticNWennyOldManPerformanceUpgradeItemProc ,pParent);
//
//		m_pNWennyPerformanceListview = new CListView(this);
//		m_pNWennyPerformanceButton1 = new CButton(this);
//		m_pNWennyPerformanceButton2 = new CButton(this);
//
//		
//
//
//void CNWennyOldManPerformanceUpgradeItem::Show()
//{
//
//
//
//void CNWennyOldManPerformanceUpgradeItem::Hide()
//{
//	CDialogController::Show( false );
//}
//
//
//
//void CALLBACK CNWennyOldManPerformanceUpgradeItem::StaticNWennyOldManPerformanceUpgradeItemProc(CControllerMgr *pControllerMgr, UINT nEvent, int nControlID, CControllerObj *pControl)
//{
//	CNWennyOldManPerformanceUpgradeItem *pThis = (CNWennyOldManPerformanceUpgradeItem*)pControllerMgr;
//	pThis->NWennyOldManPerformanceUpgradeItemProc( nEvent, nControlID, pControl );
//}
//
//void CALLBACK CNWennyOldManPerformanceUpgradeItem::NWennyOldManPerformanceUpgradeItemProc(UINT nEvent, int nControlID, CControllerObj* pControl)
//{
//
//	cltClient *pclclient = (cltClient *)pclClient;
//	TCHAR Nbuffer[512]=TEXT(" ");
//		
//		
//	switch( nControlID )
//	{
//	case NWENNYMANCHILD2_LISTVIEW:
//		{			
//			switch(nEvent)	
//			{
//			case EVENT_LISTVIEW_LBUTTONDOWN:
//				{
//                    m_siSelectIndex = m_pNWennyPerformanceListview->GetSelectedItemIndex();
//					cltItem clDestItem;
//					clDestItem.Init();
//					
//					SI32 ScrollUnique;
//					SI32 ScrollNum;
//					TCHAR *ScrollName = NULL;
//					
//			
//					// 개조 가능한 아이템 인 경우.
//					SI32 returnval = 0;
//					if ( pclClient->pclItemManager->GetScrollForTune2(
//						m_clUserItem[ m_siSelectIndex ],
//						&ScrollUnique,
//						&ScrollNum,
//						&clDestItem,
//						&returnval) )
//					{								
//						TCHAR Temp[ 512 ] = TEXT("");
//						if ( pclClient->pclItemManager->GetExplain( &clDestItem, Temp ) )
//						{
//
//
//		}
//		break;
//
//	case NWENNYMANCHILD2_BUTTON1:
//		{				
//			switch(nEvent)	
//				{			
//				case EVENT_BUTTON_CLICKED:
//					{						
//						if ( IsChangedInvItem() )						
//							LoadPerformanceUpgradeItemData();
//
//
//						if ( m_siSelectIndex < 0 )
//						{
//							TCHAR* pTitle = GetTxtFromMgr(1898);
//							TCHAR* pText  = GetTxtFromMgr(1899);
//
//							pclclient->m_pDialog[ NOTIFYMSG_DLG ]->SetText( pTitle, pText );
//							break;
//						}
//						
//						if ( m_clUserItem[ m_siSelectIndex ].siUnique < 1 )
//						{
//							break;
//						}
//						
//						if (m_clUserItem[ m_siSelectIndex ].CanPile( pclClient->pclItemManager ) )
//						{
//							TCHAR* pTitle = GetTxtFromMgr(1907);
//							TCHAR* pText  = GetTxtFromMgr(1908);
//
//
//							pclclient->m_pDialog[ NOTIFYMSG_DLG ]->SetText( pTitle, pText );
//							break;
//						}
//
//						if ( pclClient->pclCM->CR[1]->pclCI->clCharItem.GetItemNum(ITEMUNIQUE(24005)) < 1 )
//						{
//							TCHAR* pTitle = GetTxtFromMgr(1907);
//							TCHAR* pText  = GetTxtFromMgr(1909);
//
//							pclclient->m_pDialog[ NOTIFYMSG_DLG ]->SetText( pTitle, pText );
//							break;
//						}
//						
//						cltItem clDestItem;
//						clDestItem.Init();
//						
//						SI32 ScrollUnique;
//						SI32 ScrollNum;
//						TCHAR *ScrollName = NULL;
//
//						SI32 returnval = 0;
//						if ( ! pclClient->pclItemManager->GetScrollForTune2(
//							m_clUserItem[ m_siSelectIndex ],
//							&ScrollUnique,
//							&ScrollNum,
//							&clDestItem,
//							&returnval) )
//						{
//							switch(returnval)
//							{
//							case SCROLLTUNE_ERR_MINDAMAGE:
//								{
//								{
//								{
//							default:
//								{
//							
//							break;
//						}
//
//						ScrollName = (TCHAR*)pclClient->pclItemManager->GetName( ScrollUnique );
//						if ( ScrollName == NULL || _tcslen ( ScrollName ) < 1 )
//						{
//							break;
//						}
//						
//						SI16 ScrollItemPos = pclClient->pclCM->CR[1]->pclCI->clCharItem.GetItemPos( ScrollUnique );
//						
//						
//						if ( ScrollItemPos < 0 )
//						{
//							ScrollName = (TCHAR*)pclClient->pclItemManager->GetName( ScrollUnique );
//							
//							if ( ScrollName != NULL )
//							{
//							
//							break;
//						}
//						
//						if ( pclClient->pclCM->CR[1]->pclCI->clCharItem.clItem[ ScrollItemPos ].GetItemNum() < ScrollNum )
//						{
//							ScrollName = (TCHAR*)pclClient->pclItemManager->GetName( ScrollUnique );
//							
//							if ( ScrollName != NULL )
//							{
//							
//							break;
//						}
//						
//
//						/*
//						if (  MessageBox(NULL, buffer, pTitle, MB_ICONQUESTION | MB_YESNO) == IDYES )
//						{
//						*/
//
//						stMsgBox MsgBox;
//
//						CControllerMgr *pParent = NULL;
//						pParent = this->GetParentDialog();
//						
//						
//
//
//
//	case NWENNYMANCHILD2_BUTTON2:
//		{			
//			switch(nEvent)	
//				{			
//				case EVENT_BUTTON_CLICKED:
//					{		
//
//
//
//
//	return;
//}
//
//void CNWennyOldManPerformanceUpgradeItem::Action()
//{
//			
//	if(IsChangedInvItem())
//	{
//		LoadPerformanceUpgradeItemData();
//	}
//
//}
//
//
//void CNWennyOldManPerformanceUpgradeItem::LoadPerformanceUpgradeItemData()
//{
//	   
//	
//	
//	SI32 ScrollUnique;
//	SI32 ScrollNum;
//
//		
//		
//	for ( SI32 i = 0; i < MAX_ITEM_PER_PERSON; ++i )
//	{
//		m_clUserItem[ i ].Set( &pclClient->pclCM->CR[id]->pclCI->clCharItem.clItem[ i ] );			
//        clDestItem.Init();
//		if ( m_clUserItem[ i ].siUnique > 0 )
//		{
//			if ( pclClient->pclItemManager->GetItemGImageFileIndexAndFont( m_clUserItem[ i ].siUnique, &GlobalImageIndex, &GlobalImageFont ) )
//			{
//				TCHAR *ItemName = (TCHAR*)pclClient->pclItemManager->GetName( m_clUserItem[ i ].siUnique );
//
//				if ( ItemName )
//				{
//					TCHAR ToolTipMsg[ MAX_TOOLTIP_MSG_SIZE ] = TEXT("");
//					pclClient->pclItemManager->GetExplain( &m_clUserItem[ i ], ToolTipMsg );
//
//                    SI32 returnval = 0;
//					if ( i >= StartPos && i < StartPos + MAX_ITEM_PER_PERSON  && pclClient->pclItemManager->GetScrollForTune2( m_clUserItem[i], &ScrollUnique, &ScrollNum, &clDestItem, &returnval ) )
//					{
//
//						stListViewItemData ListViewItemData;
//						ListViewItemData.Set( GlobalImageIndex, GlobalImageFont, i - StartPos, m_clUserItem[ i ].siItemNum, ItemName, ToolTipMsg );														
//						m_pNWennyPerformanceListview->InsertItem( &ListViewItemData );
//						
//
//
//
//void CNWennyOldManPerformanceUpgradeItem::PerformanceUpgradeItemSuccess()
//{
//    cltClient *pclclient = (cltClient *)pclClient;
//	TCHAR* pText = GetTxtFromMgr(1921);
//	(((CNWennyOldMan*)pclclient->m_pDialog[ NWENNYMAN_DLG])->m_pNWennyEdit)->SetText(pText);	
//
//		
//	if(IsChangedInvItem())
//	{
//
//
//
//
//
//BOOL CNWennyOldManPerformanceUpgradeItem::IsChangedInvItem()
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
//void  CNWennyOldManPerformanceUpgradeItem::RetMsgBox( bool RetValue, SI16 MsgIndex, BYTE *pData, SI16 DataLen )
//{
//
//	cltClient *pclclient = (cltClient*)pclClient;
//	
//	switch( MsgIndex )
//	{
//	case 1:
//		{
//			if ( pData == NULL || DataLen < 1 )
//			{
//				return;
//			}
//			if ( RetValue )
//			{
//				//SI32 *m_siSelectIndex= (SI32 *)pData;
//				//SI32 *m_siVillage = (SI32 *)&pData[4];
//                //cltItem					m_clUserItem[ MAX_ITEM_PER_PERSON ];
//				
//					
//
//}