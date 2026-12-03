#include "GameDB.h"
#include "IDBTransport.h"

#include <cstdio>
#include <cstring>

// Globals expected by DBMsg*.cpp, DBGameProtocol*.cpp, DBLogProtocol.cpp, and BillSocket_Germany.cpp
int  g_requestCount = 0;
int  g_lastRequestCount = 0;
int  g_responseCount = 0;
int  g_lastResponseCount = 0;
BOOL g_bRun = TRUE;

char g_dbname[128] = {};
char g_dbid[128] = {};
char g_dbpw[128] = {};

char g_logdbname[128] = {};
char g_logdbid[128] = {};
char g_logdbpw[128] = {};

char g_GameServerName[50] = {};
char g_BillingServerIP[256] = {};
UI16 g_BillingServerPort = 0;
UI32 g_BillingTimeOut = 10000;
SI32 g_BillingMode = HANGAME_BILLINGMODE_NEVERBILL;

char g_szServiceArea[12] = "ENGLISH";
char g_szServiceMode[8] = "REAL";

namespace {
GameDBCore::LogDispatchFn g_pfnLogDispatch = nullptr;
GameDBCore::ErrorQueryFn  g_pfnErrorQuery = nullptr;
} // namespace

void SendLogMsg(sPacketHeader* pPacket) {
    if (!pPacket) return;
    if (pPacket->usCmd == DBLOGMSG_QUERYSTRING) {
        return;
    }
    if (g_pfnLogDispatch) {
        g_pfnLogDispatch(pPacket);
    }
}

void RichODBC_ErroyQuery(const char* pszErrorQuery) {
    if (g_pfnErrorQuery) {
        g_pfnErrorQuery(pszErrorQuery);
        return;
    }
    if (pszErrorQuery && pszErrorQuery[0]) {
        printf("[GameDBCore][ODBC] %s\n", pszErrorQuery);
    }
}

namespace GameDBCore {

void ConfigureGlobals(
    const char* szGameDBName,
    const char* szGameDBUser,
    const char* szGameDBPass,
    const char* szLogDBName,
    const char* szLogDBUser,
    const char* szLogDBPass,
    const char* szServiceArea,
    const char* szServiceMode,
    const char* szBillingIP,
    UI16 usBillingPort,
    UI32 uiBillingTimeOut,
    const char* szGameServerName) {
    strncpy_s(g_dbname, sizeof(g_dbname), szGameDBName ? szGameDBName : "", _TRUNCATE);
    strncpy_s(g_dbid, sizeof(g_dbid), szGameDBUser ? szGameDBUser : "", _TRUNCATE);
    strncpy_s(g_dbpw, sizeof(g_dbpw), szGameDBPass ? szGameDBPass : "", _TRUNCATE);
    strncpy_s(g_logdbname, sizeof(g_logdbname), szLogDBName ? szLogDBName : "", _TRUNCATE);
    strncpy_s(g_logdbid, sizeof(g_logdbid), szLogDBUser ? szLogDBUser : "", _TRUNCATE);
    strncpy_s(g_logdbpw, sizeof(g_logdbpw), szLogDBPass ? szLogDBPass : "", _TRUNCATE);
    strncpy_s(g_szServiceArea, sizeof(g_szServiceArea), szServiceArea ? szServiceArea : "ENGLISH", _TRUNCATE);
    strncpy_s(g_szServiceMode, sizeof(g_szServiceMode), szServiceMode ? szServiceMode : "REAL", _TRUNCATE);
    strncpy_s(g_BillingServerIP, sizeof(g_BillingServerIP), szBillingIP ? szBillingIP : "127.0.0.1", _TRUNCATE);
    g_BillingServerPort = usBillingPort;
    g_BillingTimeOut = uiBillingTimeOut;
    g_BillingMode = HANGAME_BILLINGMODE_NEVERBILL;
    strncpy_s(g_GameServerName, sizeof(g_GameServerName), szGameServerName ? szGameServerName : "", _TRUNCATE);
}

void SetHooks(LogDispatchFn logFn, ErrorQueryFn errFn) {
    g_pfnLogDispatch = logFn;
    g_pfnErrorQuery = errFn;
}

} // namespace GameDBCore
