#include "AuthService.h"

#include <cstdio>
#include <cstring>

namespace Unified {

namespace {

constexpr uint64_t kTicketTtlMs = 60000ULL;
constexpr uint64_t kRateWindowMs = 60000ULL;
constexpr int      kMaxFailsPerWindow = 12;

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

bool AuthService::Start(const DbConnConfig& accountDbCfg) {
    return pool_.Start(accountDbCfg);
}

void AuthService::Stop() {
    pool_.Stop();
    {
        std::lock_guard<std::mutex> lk(ticketMutex_);
        tickets_.clear();
    }
    {
        std::lock_guard<std::mutex> lk(rateMutex_);
        rateMap_.clear();
    }
}

bool AuthService::IsRateLimited(const char* clientIP) {
    if (!clientIP || !clientIP[0] || strcmp(clientIP, "127.0.0.1") == 0) {
        return false;
    }
    uint64_t now = GetTickCount64();
    std::lock_guard<std::mutex> lk(rateMutex_);
    auto it = rateMap_.find(clientIP);
    if (it == rateMap_.end()) return false;
    if (now - it->second.windowStartMs > kRateWindowMs) {
        rateMap_.erase(it);
        return false;
    }
    return it->second.failCount >= kMaxFailsPerWindow;
}

void AuthService::RecordFailure(const char* clientIP) {
    if (!clientIP || !clientIP[0] || strcmp(clientIP, "127.0.0.1") == 0) {
        return;
    }
    uint64_t now = GetTickCount64();
    std::lock_guard<std::mutex> lk(rateMutex_);
    auto& b = rateMap_[clientIP];
    if (b.windowStartMs == 0 || (now - b.windowStartMs > kRateWindowMs)) {
        b.windowStartMs = now;
        b.failCount = 1;
    } else {
        b.failCount++;
    }
}

void AuthService::ClearFailures(const char* clientIP) {
    if (!clientIP || !clientIP[0]) return;
    std::lock_guard<std::mutex> lk(rateMutex_);
    rateMap_.erase(clientIP);
}

void AuthService::PurgeExpiredLocked(uint64_t nowMs) {
    for (auto it = tickets_.begin(); it != tickets_.end();) {
        if (nowMs > it->second.ullExpiresMs) {
            it = tickets_.erase(it);
        } else {
            ++it;
        }
    }
}

int32_t AuthService::MintUniqueAuthKeyLocked() {
    for (int attempt = 0; attempt < 16; ++attempt) {
        uint32_t raw = 0;
        if (!GenerateRandomBytes(reinterpret_cast<uint8_t*>(&raw), sizeof(raw))) {
            raw = static_cast<uint32_t>(GetTickCount64() ^ reinterpret_cast<uintptr_t>(&raw));
        }
        int32_t candidate = static_cast<int32_t>(raw & 0x7FFFFFFFU);
        if (candidate <= 1000) candidate += 1001;
        if (tickets_.find(candidate) == tickets_.end()) {
            return candidate;
        }
    }
    return 0;
}

void AuthService::SubmitFrontLogin(const FrontLoginJob& job, FrontLoginReplyFn cb) {
    if (IsRateLimited(job.userIP)) {
        printf("[Unified::AuthService] Rate-limited Front login for user=%s ip=%s\n", job.userid, job.userIP);
        FrontLoginResponseData resp;
        resp.usPacketUnique = job.usPacketUnique;
        resp.usFrontCharID = job.usFrontCharID;
        resp.usResult = 5;
        resp.siAuthKey = 0;
        CopySafe(resp.userid, job.userid);
        if (cb) cb(resp);
        return;
    }

    pool_.EnqueueFrontLogin(job, [this, cb = std::move(cb)](const FrontLoginDbOutcome& out) {
        FrontLoginResponseData resp;
        resp.usPacketUnique = out.usPacketUnique;
        resp.usFrontCharID = out.usFrontCharID;
        CopySafe(resp.userid, out.userid);
        resp.siGameMasterLevel = out.siGameMasterLevel;
        resp.siBlockMode = out.siBlockMode;
        resp.siBlockYear = out.siBlockYear;
        resp.siBlockMonth = out.siBlockMonth;
        resp.siBlockDay = out.siBlockDay;
        resp.siBlockHour = out.siBlockHour;
        resp.siBlockMin = out.siBlockMin;
        CopySafe(resp.szBlockReason, out.szBlockReason);
        resp.bAlreadyMakeCharSwitch = out.bAlreadyMakeCharSwitch;
        CopySafe(resp.szServerName, out.szServerName);
        resp.siAccountStatus = (out.siAccountStatus == -1) ? 0 : out.siAccountStatus;
        resp.uiRealAge = out.uiRealAge;

        if (out.idnum > 0) {
            ClearFailures(out.userIP);

            PendingAuthTicket ticket;
            ticket.uiIDNum = static_cast<uint32_t>(out.idnum);
            CopySafe(ticket.userid, out.userid);
            CopySafe(ticket.clientIP, out.userIP);
            ticket.siGameMasterLevel = out.siGameMasterLevel;
            ticket.siSex = out.siSex;
            ticket.siBlockMode = out.siBlockMode;
            ticket.siBlockYear = out.siBlockYear;
            ticket.siBlockMonth = out.siBlockMonth;
            ticket.siBlockDay = out.siBlockDay;
            ticket.siBlockHour = out.siBlockHour;
            ticket.siBlockMin = out.siBlockMin;
            CopySafe(ticket.szBlockReason, out.szBlockReason);
            ticket.siAccountStatus = resp.siAccountStatus;
            ticket.siPlayingTime = out.siPlayingTime;
            ticket.siDormancyState = out.siDormancyState;

            uint64_t now = GetTickCount64();
            ticket.ullExpiresMs = now + kTicketTtlMs;

            int32_t mintedKey = 0;
            {
                std::lock_guard<std::mutex> lk(ticketMutex_);
                PurgeExpiredLocked(now);
                mintedKey = MintUniqueAuthKeyLocked();
                if (mintedKey > 0) {
                    ticket.siAuthKey = mintedKey;
                    tickets_[mintedKey] = ticket;
                }
            }

            if (mintedKey > 0) {
                resp.usResult = 0;
                resp.siAuthKey = mintedKey;
            } else {
                resp.usResult = 5;
                resp.siAuthKey = 0;
            }
        } else {
            RecordFailure(out.userIP);
            resp.usResult = (out.idnum < 0) ? static_cast<uint16_t>(-out.idnum) : 1;
            resp.siAuthKey = 0;
        }

        if (cb) cb(resp);
    });
}

void AuthService::SubmitGMToolLogin(const GMToolLoginJob& job, GMToolReplyFn cb) {
    pool_.EnqueueGMToolLogin(job, std::move(cb));
}

bool AuthService::ConsumeGameTicket(int32_t siAuthKey, const char* userid, const char* clientIP, PendingAuthTicket& outTicket) {
    if (siAuthKey <= 0 || !userid || !userid[0]) {
        return false;
    }
    uint64_t now = GetTickCount64();
    std::lock_guard<std::mutex> lk(ticketMutex_);
    PurgeExpiredLocked(now);

    auto it = tickets_.find(siAuthKey);
    if (it == tickets_.end()) {
        return false;
    }

    const PendingAuthTicket& t = it->second;
    bool userMatch = (_stricmp(t.userid, userid) == 0);
    bool ipMatch = (!t.clientIP[0] || !clientIP || strcmp(t.clientIP, clientIP) == 0 ||
                    strcmp(t.clientIP, "127.0.0.1") == 0 || strcmp(clientIP, "127.0.0.1") == 0);

    if (!userMatch || !ipMatch) {
        printf("[Unified::AuthService] Rejected ticket mismatch user=%s ticketUser=%s ip=%s ticketIP=%s\n",
               userid, t.userid, clientIP ? clientIP : "", t.clientIP);
        tickets_.erase(it);
        return false;
    }

    outTicket = t;
    tickets_.erase(it);
    return true;
}

size_t AuthService::GetPendingTicketCount() const {
    std::lock_guard<std::mutex> lk(ticketMutex_);
    return tickets_.size();
}

} // namespace Unified
