#include "..\Common\CommonHeader.h"

#include "..\Client\Client.h"
#include "..\Server\Server.h"

#include <MainFunction.h>

#include "..\Client\Music\Music.h"
#include "..\Lib\Sound\SoundMgr.h"
#include "..\MapEdit\MapEdit.h"
#include "MagicMgr\MagicMgr.h"

#include "Map\Map.h"
#include "Char\CharManager\CharManager.h"
#include "Map\Map.h"
#include "Bullet\bullet.h"
#include "Smoke\Smoke.h"


// 실제 게임의 루틴이 들어있는 함수 
// 리턴값: 0 -> normal
SHORT cltCommonLogic::GameProcess()
{
	// 현재 지도가 정상적으로 로딩되어 있지 않다는 것은 
	// 서버로부터 아직 데이터를 받지 못했음을 의미하는 것으로 게임을 진행해서는 안된다. 
	if(pclMapManager == NULL)return 0;
	if(pclMapManager->pclCurrentMap == NULL)return 0;

	if(GameOverHead()==TRUE)return 0;
	
	GameAction();

	return 0;
}

