#pragma once

#include "UnifiedConfig.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Unified {

struct FrontLoginJob {
    uint16_t usPacketUnique = 0;
    uint16_t usFrontCharID = 0;
    int32_t  accountStatus = 0;
    char     userid[40] = {};
    char     userpw[40] = {};
    char     userIP[20] = {};
    char     macaddress[20] = {};
    char     blackbox[261] = {};
};

struct FrontLoginDbOutcome {
    uint16_t usPacketUnique = 0;
    uint16_t usFrontCharID = 0;

    int32_t  idnum = -1;
    int16_t  siGameMasterLevel = 0;
    int16_t  siSex = 0;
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
    char     userid[20] = {};
    char     userIP[20] = {};
    uint8_t  uiRealAge = 0;
    int32_t  siPlayingTime = -1;
    int16_t  siDormancyState = 0;
};

struct GMToolLoginJob {
    uint16_t usCharID = 0;
    char     userid[20] = {};
    char     userpw[20] = {};
};

struct GMToolLoginOutcome {
    uint16_t usCharID = 0;
    char     userid[20] = {};
    int32_t  siMasterLevel = 0;
};

/// Dedicated multi-threaded RichODBC worker pool for GZAccountDB (rsp_IDNumGet, rsp_GameAuth, rsp_IsManager).
class AccountDBPool {
public:
    using FrontLoginCallback = std::function<void(const FrontLoginDbOutcome&)>;
    using GMToolCallback = std::function<void(const GMToolLoginOutcome&)>;

    AccountDBPool() = default;
    ~AccountDBPool();

    AccountDBPool(const AccountDBPool&) = delete;
    AccountDBPool& operator=(const AccountDBPool&) = delete;

    bool Start(const DbConnConfig& cfg);
    void Stop();

    void EnqueueFrontLogin(const FrontLoginJob& job, FrontLoginCallback cb);
    void EnqueueGMToolLogin(const GMToolLoginJob& job, GMToolCallback cb);

    bool   IsHealthy() const;
    size_t GetQueueDepth() const;

private:
    struct WorkItem {
        enum Type { FRONT_LOGIN, GMTOOL_LOGIN } type = FRONT_LOGIN;
        FrontLoginJob      frontJob;
        FrontLoginCallback frontCb;
        GMToolLoginJob     gmJob;
        GMToolCallback     gmCb;
    };

    void WorkerLoop(int workerIndex);

    DbConnConfig               cfg_;
    std::atomic<bool>          running_{false};
    std::vector<std::thread>   workers_;
    std::vector<int>           workerHealthy_;
    mutable std::mutex         queueMutex_;
    std::condition_variable    queueCv_;
    std::deque<WorkItem>       queue_;
};

} // namespace Unified
