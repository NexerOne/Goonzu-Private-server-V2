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

enum	{ LOGIN_READY, LOGIN_OK, LOGIN_CANCEL, LOGIN_ID_REGIST };

#endif