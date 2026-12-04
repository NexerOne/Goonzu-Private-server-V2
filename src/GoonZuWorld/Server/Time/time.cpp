#include "..\..\Client\Client.h"
#include "..\..\Server\Server.h"

#include "Char\CharManager\CharManager.h"

#include "mytime.h"
#include "..\..\Client\Music\Music.h"

extern cltCommonLogic* pclClient;


//------------------------------------------
// cltTime
//------------------------------------------
cltTime::cltTime()
{
	bDayChangedSwitch	= false;
}


BOOL cltTime::Action(bool bforcetimeswitch)
{
	SI32 id;
	TCHAR buffer[256];
	BOOL rtnval = FALSE;

	// 날짜가 변경되었음을 초기화한다. 
	bDayChangedSwitch	= false;

	if(pclClient->GetFrame() % 40 != 0)return FALSE;

	if(clDate.IncreaseTime(&bDayChangedSwitch, bforcetimeswitch) == TRUE)
	{
		if(clDate.GetDateText(buffer) == TRUE)
		{
			pclClient->SetStatusBarText(buffer, 1);

			// 클라이언트로 현재 시간을 보낸다. 
			SI32 index = 0;
			while(id = pclClient->pclCM->GetCharOrder(index))
			{
				index++;

				SI32 charunique	=	pclClient->pclCM->CR[id]->GetCharUnique();
				
				// 사용자인 컴에게만 전달한다. 
				if(pclClient->pclCM->CR[id]->IsValidConnection() == true)
				{
					cltMsg clMsg(GAMEMSG_RESPONSE_DATE, sizeof(cltDate), (BYTE*)(BYTE*)&clDate);
					
					pclClient->pclCM->CR[id]->SendNetMsg((sPacketHeader*)&clMsg);
					
				}

			}
		}

		rtnval = TRUE;
	}


	// 시간을 DB에 저장한다. 
	((cltServer*)pclClient)->UpdateDBTime(&clDate);


	return rtnval;
}
