#pragma once

#include "AdminControlServer.h"
#include "AuthService.h"
#include "FrontGateway.h"
#include "InProcessDBBus.h"
#include "UnifiedConfig.h"
#include "../../../Server/AuthServer/AuthMsg.h"

#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace Unified {

/// Coordinates UnifiedConfig, AccountDBPool, AuthService, FrontGateway, InProcessDBBus, and AdminControlServer
/// inside Goonzu_Server.exe.
class UnifiedServerRuntime {
public:
    using GMOrderFn = std::function<bool(const char*)>;
    using GMToolAuthReplyFn = std::function<void(const sResponse_GMToolAuth&)>;
    using ShutdownFn = std::function<void()>;

    UnifiedServerRuntime() = default;
    ~UnifiedServerRuntime();

    bool Init(const char* configPath, ShutdownFn shutdownFn);
    bool Start();
    void Stop();

    bool IsEnabled() const { return enabled_; }
    const UnifiedConfig& GetConfig() const { return cfg_; }
    InProcessDBBus* GetDBBus() { return dbBus_.get(); }

    void SetMaintenanceState(int32_t state);
    int32_t GetMaintenanceState() const;

    void UpdateMetrics(const LiveMetricsSnapshot& snap, const GAMESERVER_GAMESERVERINFO* gsInfo);

    /// Runs on simulation thread inside cltServer::GameDBAction()
    void DrainSimulationThread(const GMOrderFn& gmOrderFn, const GMToolAuthReplyFn& gmAuthReplyFn);

    /// Validates & consumes single-use CSPRNG siAuthKey for GameServer entry.
    bool TryConsumeGameLogin(uint16_t usCharID,
                             int32_t siAuthKey,
                             const char* userid,
                             const char* clientIP,
                             sResponse_GameAuth& outResp);

    /// Enqueues async GMTool login check against GZAccountDB (rsp_IsManager).
    void SubmitGMToolAuth(uint16_t usCharID, const char* userid, const char* userpw);

private:
    bool ReloadConfig(std::string& outErr);

    std::string          configPath_;
    UnifiedConfig        cfg_;
    bool                 enabled_ = false;
    bool                 started_ = false;
    std::atomic<int32_t> maintenanceState_{2}; // 2=maintenance until DB init finishes

    std::unique_ptr<InProcessDBBus> dbBus_;
    AuthService                     authService_;
    FrontGateway         frontGateway_;
    AdminControlServer   adminServer_;
    ShutdownFn           shutdownFn_;

    std::mutex                     gmAuthMutex_;
    std::deque<sResponse_GMToolAuth> gmAuthReplies_;
};

} // namespace Unified
