#pragma once

#include "itzbase.h"

namespace GameDBCore {

/// Reply & cross-channel sink implemented by Unified::InProcessDBBus.
class IDBReplySink {
public:
    virtual ~IDBReplySink() = default;
    virtual void OnGameDBReply(int channel, const sPacketHeader* pPacket) = 0;
    virtual void OnGameDB2Reply(const sPacketHeader* pPacket) = 0;
};

using LogDispatchFn = void (*)(const sPacketHeader* pPacket);
using ErrorQueryFn = void (*)(const char* pszErrorQuery);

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
    const char* szGameServerName);

void SetHooks(LogDispatchFn logFn, ErrorQueryFn errFn);

} // namespace GameDBCore
