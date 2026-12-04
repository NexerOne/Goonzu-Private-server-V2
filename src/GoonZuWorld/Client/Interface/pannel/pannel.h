//---------------------------------
// 2003/8/27 김태곤
//---------------------------------
#ifndef _PANNEL_H
#define _PANNEL_H

#include <Directives.h>

#include "../../FontManager/FontManager.h"


#define HEALTH_SICK			0x1	   // 병들었음
#define HEALTH_HUNGRY		0x2   // 배고픔
#define HEALTH_LEPLETE		0x4   // 너무 배부름



class cltPannel
{

	enum CONST_VARIABLE
	{
		PANNEL_MAX_STRING_SIZE = 128	// 문자열 사이즈
	};
	//------------------------------------------------
	// 변수영역
	//------------------------------------------------
public:
	SI32	m_siDrawStartX;	// 판넬 그리는 시작위치 X,Y
	SI32	m_siDrawStartY;	

private:
	TCHAR	m_szDate[PANNEL_MAX_STRING_SIZE];
	TCHAR	m_szMoney[PANNEL_MAX_STRING_SIZE];
	

	//------------------------------------------------
	// 함수영역
	//------------------------------------------------
public:
	cltPannel(SI32 siDrawStartX, SI32 siDrawStartY);
	~cltPannel();

	void SetszDate(TCHAR* szDate);  // 출력할 시간 문자열 세팅
	void Draw( 
		LPDIRECTDRAWSURFACE7 lpsurface,	// 그려질 서페이스
		SI32 siRealX,					// 실제 스크린 위치
		SI32 siRealY, 
		SI32 siRandomX,					// 오토방지를 위한 가변좌표
		SI32 siRandomY
		);



};
#endif

