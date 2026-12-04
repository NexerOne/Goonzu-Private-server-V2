//---------------------------------
// 2003/5/28 김태곤
//---------------------------------
#include <CommonLogic.h>
#include "Char\CharClient\Char-Client.h"

#include "Bank-Manager.h"

#include "..\..\Resource.h"

#include "../../CommonLogic/MsgType-Bank.h"
#include "../../CommonLogic/MsgType-Structure.h"

#include "../CityHall/TaxpaymentListDlg.h"


extern cltCommonLogic* pclClient;

//------------------------------------------
// cltBankManager
//------------------------------------------
cltBankManager::cltBankManager(cltCharManager* pclcm, SI32 ranktype, TCHAR *strFileName ) : cltStructureMngBasic( MAX_BANK_TAB_NUMBER, pclcm, ranktype, strFileName )
{
}


cltBankManager::~cltBankManager()
{

}


// 전장을 신설한다.
BOOL cltBankManager::CreateBank(SI32 siunique)
{
	
	// 전장을 만든다. 
	if(pclStruct[siunique] == NULL)
	{
		pclStruct[siunique] = new cltBank(siunique);
		return TRUE;
	}
		
	return FALSE;
}



// 계좌 정보를 보여준다. 
void cltBankManager::DrawAcountInfo(HWND hDlg)
{

}

// 수수료 정보를 보여준다
void cltBankManager::DrawFeeInfo( HWND hDlg )
{
}


void cltBankManager::DrawBankInfo( HDC hdc )
{
}

// 전장 분석 정보를 보여준다. 
void cltBankManager::ShowHelpAnalyze()
{
}


// 전장의 계좌 정보를 얻어온다. 
BOOL cltBankManager::GetAcountInfo(cltAccountNum* pclaccountnum, cltBankAccount* pclAcountInfo)
{
	if(pclaccountnum == NULL)return FALSE;
	if(pclAcountInfo == NULL)return FALSE;

	SI32 ref = pclaccountnum->GetVillageUnique() ;
	if(ref == -1)return FALSE;
	if(pclStruct[ref] == NULL)return FALSE;

	return pclStruct[ref]->GetAcountInfo(pclaccountnum, pclAcountInfo);
}


// 최초 환영 인사말표시 . 
void cltBankManager::GreetingMsg(HWND hDlg)
{
	TCHAR* pText = GetTxtFromMgr(1452);
	SetMainExplain(hDlg, pText);
}

void cltBankManager::Do_WM_INITDIALOG(SI32 charunique)
{
	cltStructureMngBasic::Do_WM_INITDIALOG(charunique);
}

// PersonID를 가지고 그 사람의 cltBankAcountInfo를 구한다. 
// 전체 전장에서 검색하기 때문에 상당한 부하가 걸린다. 
BOOL cltBankManager::GetAcountInfo(SI32 personid, cltBankAccount* pclinfo)
{
	SI32 i;

	for(i = 0;i < MAX_VILLAGE_NUMBER;i++)
	{
		// 각 전장에 해당 PersonID가 있는지 확인한다. 
		if(pclStruct[i] && pclStruct[i]->GetAcountInfo(personid, pclinfo) == TRUE)
		{
			return TRUE;
		}
	}

	return FALSE;
}

// 수수료 정보를 설정한다.
BOOL cltBankManager::SetFee(SI32 villageunique, cltFee* pclfee)
{
	return pclStruct[villageunique]->SetFee(pclfee);
}


