//---------------------------------
// 2005/3/17 ¼ºÁØ¿±
//---------------------------------

#include "CommonLogic.h"
#include "../../Server/Server.h"

#include "../../lib/WebHTML/WebHTML.h"

#include "GameEvent.h"

#include "MsgType-Person.h"
#include "MsgType-System.h"
#include "MsgType-Item.h"

#include "Char/CharManager/CharManager.h"
#include "Char/CharServer/Char-Server.h"

#include "DBMsg-item.h"
#include "DBMsg-Person.h"

extern cltCommonLogic* pclClient;


cltGameEvent::cltGameEvent()
{
	Init();
}

cltGameEvent::~cltGameEvent()
{
}


void cltGameEvent::Init()
{
	//m_siWinPrizeMemebers = 0 ;
	//m_siTotalCheckMemebers = 0 ;

	m_siPara1 = 0 ;
	m_siPara2 = 0 ;
}

bool cltGameEvent::CheckPrizeEvent(SI32 id,SI32 ticket)
{



	return true ;
}

void cltGameEvent::GetItemUniqueAndNumRamdomSelect(SI32 * unique , SI32 * num)
{
}