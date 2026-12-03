#pragma once

#include "AccountDBPool.h"

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>

namespace Unified {

struct PendingAuthTicket {
    int32_t  siAuthKey = 0;
    uint32_t uiIDNum = 0;
    char     userid[20] = {};
    char     clientIP[20] = {};
    int16_t  siGameMasterLevel = 0;
    int16_t  siSex = 0;
    int32_t  siBlockMode = 0;
    int32_t  siBlockYear = 0;
    int32_t  siBlockMonth = 0;
    int32_t  siBlockDay = 0;
    int32_t  siBlockHour = 0;
    int32_t  siBlockMin = 0;
    char     szBlockReason[30] = {};
    int32_t  siAccountStatus = 0;
    int32_t  siPlayingTime = -1;
    int16_t  siDormancyState = 0;
    uint64_t ullExpiresMs = 0;
};

struct FrontLoginResponseData {
    uint16_t usPacketUnique = 0;
    uint16_t usFrontCharID = 0;
    uint16_t usResult = 1;
    int32_t  siAuthKey = 0;
    char     userid[20] = {};
    int16_t  siGameMasterLevel = 0;
    int32_t  siBlockMode = 0;
    int32_t  siBlockYear = 0;
    int32_t  siBlockMonth = 0;
    int32_t  siBlockDay = 0;
    int32_t  siBlockHour = 0;
    int32_t  siBlockMin = 0;
    char     szBlockReason[30] = {};
    bool     bAlreadyMakeCharSwitch = false;
    char     szServerName[20] = {};
    int32_t  siAccountStatus = 0;
    uint8_t  uiRealAge = 0;
};

/// Single-use CSPRNG ticket issuer, per-IP rate limiter, and AccountDB broker.
class AuthService {
public:
    using FrontLoginReplyFn = std::function<void(const FrontLoginResponseData&)>;
    using GMToolReplyFn = std::function<void(const GMToolLoginOutcome&)>;

    bool Start(const DbConnConfig& accountDbCfg);
    void Stop();

    void SubmitFrontLogin(const FrontLoginJob& job, FrontLoginReplyFn cb);
    void SubmitGMToolLogin(const GMToolLoginJob& job, GMToolReplyFn cb);

    /// Validates & consumes single-use CSPRNG siAuthKey for GameServer entry (in-RAM, ~1 us).
    bool ConsumeGameTicket(int32_t siAuthKey, const char* userid, const char* clientIP, PendingAuthTicket& outTicket);

    size_t GetPendingTicketCount() const;
    bool   IsDbHealthy() const { return pool_.IsHealthy(); }

private:
    struct RateBucket {
        uint64_t windowStartMs = 0;
        int      failCount = 0;
    };

    bool IsRateLimited(const char* clientIP, const char* userid);
    void RecordFailure(const char* clientIP, const char* userid);
    void ClearFailures(const char* clientIP, const char* userid);
    int32_t MintUniqueAuthKeyLocked();
    void PurgeExpiredLocked(uint64_t nowMs);

    AccountDBPool pool_;

    mutable std::mutex                             ticketMutex_;
    std::unordered_map<int32_t, PendingAuthTicket> tickets_;

    std::mutex                                  rateMutex_;
    std::unordered_map<std::string, RateBucket> rateMap_;
    std::unordered_map<std::string, RateBucket> accountRateMap_;
};

} // namespace Unified
