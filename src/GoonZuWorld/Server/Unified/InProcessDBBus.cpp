#include "InProcessDBBus.h"

#include "../../../DBManager/GameDBManager_World/DBGameProtocol.h"
#include "../../../DBManager/GameDBManager_World/DBGameProtocol2.h"
#include "../../../DBManager/GameDBManager_World/DBLogProtocol.h"

#include <cstdio>
#include <cstring>

namespace Unified {

namespace {

InProcessDBBus* g_activeBus = nullptr;

std::vector<uint8_t> CopyPacketBytes(const sPacketHeader* pPacket) {
    if (!pPacket || pPacket->usSize < sizeof(sPacketHeader) || pPacket->usSize > 32768) {
        return {};
    }
    const auto* raw = reinterpret_cast<const uint8_t*>(pPacket);
    return std::vector<uint8_t>(raw, raw + pPacket->usSize);
}

template <typename ProtoT>
void SafeProcessPacket(ProtoT& proto, const sPacketHeader* pPacket, const char* tag) {
    __try {
        proto.ProcessInProcessPacket(pPacket);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        printf("[InProcessDBBus][SEH] Caught exception 0x%08X in %s cmd=%u size=%u\n",
               GetExceptionCode(), tag, pPacket ? pPacket->usCmd : 0, pPacket ? pPacket->usSize : 0);
    }
}

} // namespace

void InProcessDBBus::LogDispatchTrampoline(const sPacketHeader* pPacket) {
    if (g_activeBus && pPacket) {
        g_activeBus->EnqueueLogRequest(pPacket);
    }
}

void InProcessDBBus::ErrorQueryTrampoline(const char* pszErrorQuery) {
    if (pszErrorQuery && pszErrorQuery[0]) {
        printf("[InProcessDBBus][ODBC Error] %s\n", pszErrorQuery);
    }
}

InProcessDBBus::~InProcessDBBus() {
    Stop();
}

bool InProcessDBBus::Start(const UnifiedConfig& cfg) {
    Stop();
    cfg_ = cfg;

    GameDBCore::ConfigureGlobals(
        cfg_.game_db.database.c_str(),
        cfg_.game_db.user.c_str(),
        cfg_.game_db.password.c_str(),
        cfg_.log_db.database.c_str(),
        cfg_.log_db.user.c_str(),
        cfg_.log_db.password.c_str(),
        cfg_.service_area.c_str(),
        cfg_.service_mode.c_str(),
        "127.0.0.1",
        12201,
        10000,
        cfg_.world_name.c_str());

    g_activeBus = this;
    GameDBCore::SetHooks(&InProcessDBBus::LogDispatchTrampoline, &InProcessDBBus::ErrorQueryTrampoline);

    drainingGame_.store(false);
    drainingLog_.store(false);
    running_.store(true);
    totalRequests_.store(0);
    totalResponses_.store(0);

    // Start Log worker first so Game workers can emit logs right away
    logChannel_.worker = std::thread(&InProcessDBBus::LogWorkerLoop, this);
    for (int ch = 0; ch < kGameChannels; ++ch) {
        gameChannels_[ch].worker = std::thread(&InProcessDBBus::GameWorkerLoop, this, ch);
    }
    game2Channel_.worker = std::thread(&InProcessDBBus::Game2WorkerLoop, this);

    // Wait briefly (up to 3s) for initial ODBC connections to come up
    for (int i = 0; i < 60; ++i) {
        if (IsHealthy()) break;
        Sleep(50);
    }
    printf("[Unified::InProcessDBBus] Started 7 ODBC worker threads (healthy=%s)\n", IsHealthy() ? "true" : "false");
    return true;
}

void InProcessDBBus::Stop() {
    if (!running_.load()) {
        return;
    }

    // 1. Drain GameDB + GameDB2 workers first (handlers may emit LogDB requests via SendLogMsg)
    drainingGame_.store(true);
    for (int ch = 0; ch < kGameChannels; ++ch) {
        gameChannels_[ch].reqCv.notify_all();
    }
    game2Channel_.reqCv.notify_all();

    for (int ch = 0; ch < kGameChannels; ++ch) {
        if (gameChannels_[ch].worker.joinable()) {
            gameChannels_[ch].worker.join();
        }
    }
    if (game2Channel_.worker.joinable()) {
        game2Channel_.worker.join();
    }

    // 2. Now drain all LogDB requests emitted during simulation & GameDB shutdown
    drainingLog_.store(true);
    logChannel_.reqCv.notify_all();
    if (logChannel_.worker.joinable()) {
        logChannel_.worker.join();
    }

    running_.store(false);
    GameDBCore::SetHooks(nullptr, nullptr);
    if (g_activeBus == this) {
        g_activeBus = nullptr;
    }

    for (int ch = 0; ch < kGameChannels; ++ch) {
        std::lock_guard<std::mutex> lk(gameChannels_[ch].repMutex);
        gameChannels_[ch].repQueue.clear();
    }
    {
        std::lock_guard<std::mutex> lk(game2Channel_.repMutex);
        game2Channel_.repQueue.clear();
    }
}

bool InProcessDBBus::IsHealthy() const {
    if (!running_.load()) return false;
    for (int ch = 0; ch < kGameChannels; ++ch) {
        if (!gameChannels_[ch].healthy.load()) {
            return false;
        }
    }
    return true;
}

bool InProcessDBBus::EnqueueGameRequest(int channel, const sPacketHeader* pPacket) {
    if (!running_.load() || channel < 0 || channel >= kGameChannels) return false;
    auto bytes = CopyPacketBytes(pPacket);
    if (bytes.empty()) return false;

    totalRequests_.fetch_add(1, std::memory_order_relaxed);
    auto& q = gameChannels_[channel];
    {
        std::lock_guard<std::mutex> lk(q.reqMutex);
        q.reqQueue.push_back(std::move(bytes));
    }
    q.reqCv.notify_one();
    return true;
}

bool InProcessDBBus::EnqueueGame2Request(const sPacketHeader* pPacket) {
    if (!running_.load()) return false;
    auto bytes = CopyPacketBytes(pPacket);
    if (bytes.empty()) return false;

    totalRequests_.fetch_add(1, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lk(game2Channel_.reqMutex);
        game2Channel_.reqQueue.push_back(std::move(bytes));
    }
    game2Channel_.reqCv.notify_one();
    return true;
}

void InProcessDBBus::EnqueueLogRequest(const sPacketHeader* pPacket) {
    if (!running_.load()) return;
    auto bytes = CopyPacketBytes(pPacket);
    if (bytes.empty()) return;

    {
        std::lock_guard<std::mutex> lk(logChannel_.reqMutex);
        logChannel_.reqQueue.push_back(std::move(bytes));
    }
    logChannel_.reqCv.notify_one();
}

void InProcessDBBus::OnGameDBReply(int channel, const sPacketHeader* pPacket) {
    if (channel < 0 || channel >= kGameChannels) return;
    auto bytes = CopyPacketBytes(pPacket);
    if (bytes.empty()) return;

    totalResponses_.fetch_add(1, std::memory_order_relaxed);
    auto& q = gameChannels_[channel];
    std::lock_guard<std::mutex> lk(q.repMutex);
    q.repQueue.push_back(std::move(bytes));
}

void InProcessDBBus::OnGameDB2Reply(const sPacketHeader* pPacket) {
    auto bytes = CopyPacketBytes(pPacket);
    if (bytes.empty()) return;

    totalResponses_.fetch_add(1, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lk(game2Channel_.repMutex);
    game2Channel_.repQueue.push_back(std::move(bytes));
}

void InProcessDBBus::DrainGameReplies(int channel, const std::function<void(const sPacketHeader*)>& fn) {
    if (channel < 0 || channel >= kGameChannels || !fn) return;
    std::deque<std::vector<uint8_t>> batch;
    {
        std::lock_guard<std::mutex> lk(gameChannels_[channel].repMutex);
        if (gameChannels_[channel].repQueue.empty()) return;
        batch.swap(gameChannels_[channel].repQueue);
    }
    for (const auto& buf : batch) {
        if (buf.size() >= sizeof(sPacketHeader)) {
            fn(reinterpret_cast<const sPacketHeader*>(buf.data()));
        }
    }
}

void InProcessDBBus::DrainGame2Replies(const std::function<void(const sPacketHeader*)>& fn) {
    if (!fn) return;
    std::deque<std::vector<uint8_t>> batch;
    {
        std::lock_guard<std::mutex> lk(game2Channel_.repMutex);
        if (game2Channel_.repQueue.empty()) return;
        batch.swap(game2Channel_.repQueue);
    }
    for (const auto& buf : batch) {
        if (buf.size() >= sizeof(sPacketHeader)) {
            fn(reinterpret_cast<const sPacketHeader*>(buf.data()));
        }
    }
}

size_t InProcessDBBus::GetTotalQueueDepth() const {
    size_t total = 0;
    for (int ch = 0; ch < kGameChannels; ++ch) {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(gameChannels_[ch].reqMutex));
        total += gameChannels_[ch].reqQueue.size();
    }
    {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(game2Channel_.reqMutex));
        total += game2Channel_.reqQueue.size();
    }
    {
        std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(logChannel_.reqMutex));
        total += logChannel_.reqQueue.size();
    }
    return total;
}

void InProcessDBBus::GameWorkerLoop(int channel) {
    auto proto = std::make_unique<DBGameProtocol>();
    BOOL ok = proto->InitInProcess(
        channel,
        this,
        cfg_.game_db.server.c_str(),
        cfg_.game_db.database.c_str(),
        cfg_.game_db.user.c_str(),
        cfg_.game_db.password.c_str(),
        &InProcessDBBus::ErrorQueryTrampoline);
    gameChannels_[channel].healthy.store(ok != FALSE);

    auto& q = gameChannels_[channel];
    while (true) {
        std::vector<uint8_t> pkt;
        {
            std::unique_lock<std::mutex> lk(q.reqMutex);
            q.reqCv.wait(lk, [&q, this]() { return !q.reqQueue.empty() || drainingGame_.load(); });
            if (q.reqQueue.empty() && drainingGame_.load()) {
                break;
            }
            pkt = std::move(q.reqQueue.front());
            q.reqQueue.pop_front();
        }
        if (pkt.size() >= sizeof(sPacketHeader)) {
            SafeProcessPacket(*proto, reinterpret_cast<const sPacketHeader*>(pkt.data()), "GameDB");
            q.healthy.store(proto->IsOdbcConnected());
        }
    }
    q.healthy.store(false);
}

void InProcessDBBus::Game2WorkerLoop() {
    auto proto = std::make_unique<DBGameProtocol2>();
    BOOL ok = proto->InitInProcess(
        this,
        cfg_.game_db.server.c_str(),
        cfg_.game_db.database.c_str(),
        cfg_.game_db.user.c_str(),
        cfg_.game_db.password.c_str());
    game2Channel_.healthy.store(ok != FALSE);

    while (true) {
        std::vector<uint8_t> pkt;
        {
            std::unique_lock<std::mutex> lk(game2Channel_.reqMutex);
            game2Channel_.reqCv.wait(lk, [this]() { return !game2Channel_.reqQueue.empty() || drainingGame_.load(); });
            if (game2Channel_.reqQueue.empty() && drainingGame_.load()) {
                break;
            }
            pkt = std::move(game2Channel_.reqQueue.front());
            game2Channel_.reqQueue.pop_front();
        }
        if (pkt.size() >= sizeof(sPacketHeader)) {
            SafeProcessPacket(*proto, reinterpret_cast<const sPacketHeader*>(pkt.data()), "GameDB2");
        }
    }
    game2Channel_.healthy.store(false);
}

void InProcessDBBus::LogWorkerLoop() {
    auto proto = std::make_unique<DBLogProtocol>();
    BOOL ok = proto->InitInProcess(
        this,
        cfg_.log_db.server.c_str(),
        cfg_.log_db.database.c_str(),
        cfg_.log_db.user.c_str(),
        cfg_.log_db.password.c_str(),
        cfg_.log_db.procedure.c_str());
    logChannel_.healthy.store(ok != FALSE);

    while (true) {
        std::vector<uint8_t> pkt;
        {
            std::unique_lock<std::mutex> lk(logChannel_.reqMutex);
            logChannel_.reqCv.wait(lk, [this]() { return !logChannel_.reqQueue.empty() || drainingLog_.load(); });
            if (logChannel_.reqQueue.empty() && drainingLog_.load()) {
                break;
            }
            pkt = std::move(logChannel_.reqQueue.front());
            logChannel_.reqQueue.pop_front();
        }
        if (pkt.size() >= sizeof(sPacketHeader)) {
            SafeProcessPacket(*proto, reinterpret_cast<const sPacketHeader*>(pkt.data()), "LogDB");
        }
    }
    logChannel_.healthy.store(false);
}

} // namespace Unified
