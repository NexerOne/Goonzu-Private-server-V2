#ifndef _LOGINCLIENT_H_
#define _LOGINCLIENT_H_

#include <Directives.h>

#include "../../Resource.h"
#include "../../Common/CommonHeader.h"

#define	LOGIN_ERROR_MSG_LENGTH			2048

struct	stLoginData
{
	TCHAR	m_strUserID[ MAX_PLAYER_NAME ];
	TCHAR	m_strUserPassword[ MAX_PLAYER_NAME ];
};

//
#define MAX_REGISTSITE_NUM				50

struct stRegistSiteInfo
{
	TCHAR	m_strSiteName[ MAX_PLAYER_NAME ];	// 사이트 명
	SI16	m_siIndex;							// 사이트 고유의 값 ( 단, goonzu 은 1 임 ) - 1부터 시작
	SI32	m_siDefaultSite;					// bool 형태인데.. _ftscanf 할려고... ㅡㅡ
};

enum	{ LOGIN_READY, LOGIN_OK, LOGIN_CANCEL, LOGIN_ID_REGIST };

#endif