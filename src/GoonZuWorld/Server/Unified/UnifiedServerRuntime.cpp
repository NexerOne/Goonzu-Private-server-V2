#include "UnifiedServerRuntime.h"

#include <cstdio>
#include <cstring>

namespace Unified {

namespace {

template <size_t N>
void CopySafe(char (&dst)[N], const char* src) {
    if (!src) {
        dst[0] = '\0';
        return;
    }
    strncpy_s(dst, N, src, _TRUNCATE);
    dst[N - 1] = '\0';
}

} // namespace

UnifiedServerRuntime::~UnifiedServerRuntime() {
    Stop();
}

bool UnifiedServerRuntime::Init(const char* configPath, ShutdownFn shutdownFn) {
    configPath_ = configPath ? configPath : "Config\\UnifiedServer.json";
    shutdownFn_ = std::move(shutdownFn);

    std::string err;
    if (!LoadUnifiedConfig(configPath_.c_str(), cfg_, &err)) {
        printf("[UnifiedServer] %s (%s) -> legacy AgentProcess fallback\n", configPath_.c_str(), err.c_str());
        enabled_ = false;
        return false;
    }

    if (!cfg_.enabled) {
        printf("[UnifiedServer] Config disabled -> legacy AgentProcess fallback\n");
        enabled_ = false;
        return false;
    }

    enabled_ = true;
    maintenanceState_.store(2);
    return true;
}

bool UnifiedServerRuntime::Start() {
    if (!enabled_ || started_) {
        return false;
    }

    if (!authService_.Start(cfg_.account_db)) {
        printf("[UnifiedServer] Failed to start AccountDBPool\n");
        return false;
    }

    if (cfg_.in_process_gamedb) {
        dbBus_ = std::make_unique<InProcessDBBus>();
        dbBus_->Start(cfg_);
    } else {
        dbBus_.reset();
    }

    frontGateway_.StartGateway(cfg_, &authService_);

    adminServer_.Start(
        cfg_.admin_bind,
        cfg_.admin_port,
        cfg_.admin_token,
        [this](std::string& err) { return ReloadConfig(err); },
        shutdownFn_);

    started_ = true;
    printf("[UnifiedServer] Core started (world_id=%u, front=:%u, game=:%u, inproc_db=%s, admin=%s:%u)\n",
           cfg_.world_id, cfg_.front_port, cfg_.game_port, cfg_.in_process_gamedb ? "true" : "false",
           cfg_.admin_bind.c_str(), cfg_.admin_port);
    return true;
}

void UnifiedServerRuntime::Stop() {
    if (!started_) {
        return;
    }
    started_ = false;
    adminServer_.Stop();
    frontGateway_.StopGateway();
    authService_.Stop();
    if (dbBus_) {
        dbBus_->Stop();
        dbBus_.reset();
    }

    std::lock_guard<std::mutex> lk(gmAuthMutex_);
    gmAuthReplies_.clear();
}

bool UnifiedServerRuntime::ReloadConfig(std::string& outErr) {
    UnifiedConfig nextCfg;
    if (!LoadUnifiedConfig(configPath_.c_str(), nextCfg, &outErr)) {
        return false;
    }
    cfg_.public_ip = nextCfg.public_ip;
    cfg_.world_name = nextCfg.world_name;
    cfg_.world_open_date = nextCfg.world_open_date;
    cfg_.notice_text = nextCfg.notice_text;
    cfg_.versions = nextCfg.versions;
    frontGateway_.UpdateDynamicConfig(cfg_);
    return true;
}

void UnifiedServerRuntime::SetMaintenanceState(int32_t state) {
    maintenanceState_.store(state);
}

int32_t UnifiedServerRuntime::GetMaintenanceState() const {
    return maintenanceState_.load();
}

void UnifiedServerRuntime::UpdateMetrics(const LiveMetricsSnapshot& snap, const GAMESERVER_GAMESERVERINFO* gsInfo) {
    if (!started_) return;
    LiveMetricsSnapshot enriched = snap;
    enriched.world_id = cfg_.world_id;
    enriched.server_id = cfg_.server_id;
    enriched.maintenance_state = maintenanceState_.load();
    enriched.front_gateway_ok = true;
    enriched.auth_db_ok = authService_.IsDbHealthy();
    enriched.in_process_gamedb = (dbBus_ != nullptr);
    if (dbBus_) {
        enriched.game_db_ok = dbBus_->IsHealthy();
        enriched.db_queue_depth = dbBus_->GetTotalQueueDepth();
        enriched.db_requests_total = dbBus_->GetTotalRequests();
        enriched.db_responses_total = dbBus_->GetTotalResponses();
    }
    enriched.front_sessions = frontGateway_.GetActiveSessionCount();
    enriched.pending_auth_tickets = authService_.GetPendingTicketCount();

    adminServer_.UpdateMetrics(enriched);
    frontGateway_.UpdateWorldSnapshot(
        static_cast<UI16>(enriched.maintenance_state >= 0 ? enriched.maintenance_state : 0),
        enriched.user_num,
        gsInfo);
}

void UnifiedServerRuntime::DrainSimulationThread(const GMOrderFn& gmOrderFn,
                                                 const GMToolAuthReplyFn& gmAuthReplyFn) {
    if (!started_) return;
    adminServer_.DrainGMOrders(gmOrderFn);

    std::deque<sResponse_GMToolAuth> replies;
    {
        std::lock_guard<std::mutex> lk(gmAuthMutex_);
        if (!gmAuthReplies_.empty()) {
            replies.swap(gmAuthReplies_);
        }
    }
    for (const auto& r : replies) {
        if (gmAuthReplyFn) {
            gmAuthReplyFn(r);
        }
    }
}

bool UnifiedServerRuntime::TryConsumeGameLogin(uint16_t usCharID,
                                               int32_t siAuthKey,
                                               const char* userid,
                                               const char* clientIP,
                                               sResponse_GameAuth& outResp) {
    memset(&outResp, 0, sizeof(outResp));
    outResp.packetHeader.usCmd = AUTHMSG_RESPONSE_GAMEAUTH;
    outResp.packetHeader.usSize = sizeof(outResp);
    outResp.usCharID = usCharID;

    PendingAuthTicket ticket;
    if (!authService_.ConsumeGameTicket(siAuthKey, userid, clientIP, ticket)) {
        outResp.uiIDNum = 0;
        return false;
    }

    outResp.uiIDNum = ticket.uiIDNum;
    outResp.siSex = ticket.siSex;
    outResp.siGameMasterLevel = ticket.siGameMasterLevel;
    outResp.siBlockMode = ticket.siBlockMode;
    outResp.siBlockYear = ticket.siBlockYear;
    outResp.siBlockMonth = ticket.siBlockMonth;
    outResp.siBlockDay = ticket.siBlockDay;
    outResp.siBlockHour = ticket.siBlockHour;
    outResp.siBlockMin = ticket.siBlockMin;
    CopySafe(outResp.szBlockReason, ticket.szBlockReason);
    outResp.siAccountStatus = ticket.siAccountStatus;
    outResp.siPlayingTime = ticket.siPlayingTime;
    outResp.uiIDNo = 0;
    outResp.siDormancyState = ticket.siDormancyState;
    return true;
}

void UnifiedServerRuntime::SubmitGMToolAuth(uint16_t usCharID, const char* userid, const char* userpw) {
    if (!started_) return;
    GMToolLoginJob job;
    job.usCharID = usCharID;
    CopySafe(job.userid, userid);
    CopySafe(job.userpw, userpw);

    authService_.SubmitGMToolLogin(job, [this](const GMToolLoginOutcome& out) {
        sResponse_GMToolAuth resp{};
        resp.packetHeader.usCmd = AUTHMSG_RESPONSE_GMTOOLAUTH;
        resp.packetHeader.usSize = sizeof(resp);
        resp.usCharID = out.usCharID;
        CopySafe(resp.userid, out.userid);
        resp.siMasterLevel = out.siMasterLevel;

        std::lock_guard<std::mutex> lk(gmAuthMutex_);
        gmAuthReplies_.push_back(resp);
    });
    SecureZeroMemory(&job, sizeof(job));
}

} // namespace Unified
