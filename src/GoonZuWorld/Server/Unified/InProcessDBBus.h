#pragma once

#include "UnifiedConfig.h"
#include "../../../DBManager/GameDBManager_World/IDBTransport.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace Unified {

/// Event-driven in-process DB worker pool replacing GameDBProcess / GameDBProcess2 / LogDBProcess TCP.
/// Owns 5 GameDB SQL workers + 1 News SQL worker + 1 LogDB SQL worker (each with 1 RichODBC connection).
class InProcessDBBus : public GameDBCore::IDBReplySink {
public:
    static constexpr int kGameChannels = 5; // DBSELECT_BASE..DBSELECT_SYSTEM

    InProcessDBBus() = default;
    ~InProcessDBBus() override;

    InProcessDBBus(const InProcessDBBus&) = delete;
    InProcessDBBus& operator=(const InProcessDBBus&) = delete;

    bool Start(const UnifiedConfig& cfg);

    /// Stops accepting new work? No: flushes ALL queued GameDB + LogDB requests to SQL before returning.
    void Stop();

    bool IsHealthy() const;

    bool EnqueueGameRequest(int channel, const sPacketHeader* pPacket);
    bool EnqueueGame2Request(const sPacketHeader* pPacket);
    void EnqueueLogRequest(const sPacketHeader* pPacket);

    void DrainGameReplies(int channel, const std::function<void(const sPacketHeader*)>& fn);
    void DrainGame2Replies(const std::function<void(const sPacketHeader*)>& fn);

    void OnGameDBReply(int channel, const sPacketHeader* pPacket) override;
    void OnGameDB2Reply(const sPacketHeader* pPacket) override;

    size_t   GetTotalQueueDepth() const;
    uint64_t GetTotalRequests() const { return totalRequests_.load(); }
    uint64_t GetTotalResponses() const { return totalResponses_.load(); }

private:
    struct ChannelQueue {
        std::mutex                         reqMutex;
        std::condition_variable            reqCv;
        std::deque<std::vector<uint8_t>>   reqQueue;

        std::mutex                         repMutex;
        std::deque<std::vector<uint8_t>>   repQueue;

        std::atomic<bool>                  healthy{false};
        std::thread                        worker;
    };

    void GameWorkerLoop(int channel);
    void Game2WorkerLoop();
    void LogWorkerLoop();

    static void LogDispatchTrampoline(const sPacketHeader* pPacket);
    static void ErrorQueryTrampoline(const char* pszErrorQuery);

    UnifiedConfig            cfg_;
    std::atomic<bool>        running_{false};
    std::atomic<bool>        drainingGame_{false};
    std::atomic<bool>        drainingLog_{false};

    ChannelQueue             gameChannels_[kGameChannels];
    ChannelQueue             game2Channel_;
    ChannelQueue             logChannel_;

    std::atomic<uint64_t>    totalRequests_{0};
    std::atomic<uint64_t>    totalResponses_{0};
};

} // namespace Unified
