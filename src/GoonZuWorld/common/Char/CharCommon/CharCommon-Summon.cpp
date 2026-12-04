//---------------------------------
// 2004/11/16 김태곤
//---------------------------------

#include "Char-Common.h"
#include "..\..\Order\Order.h"

// 소환수가 물품을 장비하고 있는가?

bool cltCharCommon::Action_Special()
{
	SetAnimation( clCurOrder.siPara1 );
	DoAnimationDelay();

	NTCHARString512	kText;
	kText = "clAniInfo.GetAniStep() = ";
	kText += SI32ToString(clAniInfo.GetAniStep());
	kText += "\n";
	OutputDebugString(kText);

	SI32 aniref			= GetKindInfo()->clCharAniManager.FindRefFromAnitype(Animation);
	SI32 framenumber	= (aniref >= 0) ? GetKindInfo()->clCharAniManager.GetFrameNum(aniref) : 0;

	//if( clAniInfo.GetAniStep() == 0 )
	if( clAniInfo.GetAniStep() == framenumber - 1 )
	{
		bHitDoneSwitch	= false;
		bBusySwitch		= false;

		return true;
	}
	else 
		return false;
}
