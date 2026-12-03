#pragma once

#include "UnifiedConfig.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace Unified {

struct LiveMetricsSnapshot {
    uint16_t world_id = 1;
    int32_t  server_id = 100;
    uint16_t fps = 0;
    uint16_t user_num = 0;
    uint16_t max_user_num = 0;
    uint16_t npc_num = 0;
    uint16_t db_latency = 0;
    int32_t  maintenance_state = 2;
    bool     db_init_complete = false;
    bool     front_gateway_ok = false;
    bool     auth_db_ok = false;
    bool     game_db_ok = false;
    bool     in_process_gamedb = true;
    size_t   db_queue_depth = 0;
    uint64_t db_requests_total = 0;
    uint64_t db_responses_total = 0;
    uint16_t front_sessions = 0;
    size_t   pending_auth_tickets = 0;
    uint64_t frame = 0;
};

/// Authenticated loopback-only HTTP+JSON control plane replacing MasterServer:8200.
class AdminControlServer {
public:
    using ReloadConfigFn = std::function<bool(std::string& outErr)>;
    using ShutdownFn = std::function<void()>;

    AdminControlServer() = default;
    ~AdminControlServer();

    AdminControlServer(const AdminControlServer&) = delete;
    AdminControlServer& operator=(const AdminControlServer&) = delete;

    bool Start(const std::string& bindIP,
               uint16_t port,
               const std::string& bearerToken,
               ReloadConfigFn reloadFn,
               ShutdownFn shutdownFn);
    void Stop();

    void UpdateMetrics(const LiveMetricsSnapshot& snap);

    /// Called by GameServer simulation thread to execute pending GM orders synchronously.
    void DrainGMOrders(const std::function<bool(const char*)>& execFn);

private:
    struct PendingGMOrder {
        std::string             order;
        std::mutex              mtx;
        std::condition_variable cv;
        bool                    done = false;
        bool                    result = false;
    };

    void AcceptLoop();
    void HandleClient(SOCKET clientSock);
    bool VerifyBearerHeader(const std::string& headers) const;

    std::string          bindIP_ = "127.0.0.1";
    uint16_t             port_ = 9095;
    std::string          token_;
    ReloadConfigFn       reloadFn_;
    ShutdownFn           shutdownFn_;

    std::atomic<bool>    running_{false};
    SOCKET               listenSock_ = INVALID_SOCKET;
    std::thread          acceptThread_;

    mutable std::mutex   metricsMutex_;
    LiveMetricsSnapshot  metrics_;

    std::mutex                                  gmMutex_;
    std::deque<std::shared_ptr<PendingGMOrder>> gmQueue_;
};

} // namespace Unified
