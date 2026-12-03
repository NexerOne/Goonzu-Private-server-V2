#pragma once

#include "AuthService.h"
#include "UnifiedConfig.h"

#include "ITZNetworkThread.h"
#include "ITZPerson.h"
#include "ITZSessionFactory.h"
#include "../../../Server/FrontServer/FrontMsg.h"

#include <deque>
#include <mutex>

namespace Unified {

class cFrontGatewayClient : public ITZPerson {
public:
    cFrontGatewayClient();
    ~cFrontGatewayClient() override;

    void Init() override;
    void Close() override;

public:
    DWORD            m_dwLastTick = 0;
    DWORD            m_dwRefreshTick = 0;
    uint16_t         m_usUnique = 0;
    bool             m_bKeyExchangeDone = false;
    CRITICAL_SECTION m_cs{};
};

/// In-process replacement for FrontServer.exe (:5700).
/// Speaks exact FRONTMSG_* wire protocol with Goonzu_Client.exe.
class FrontGateway : public ITZNetworkThread {
public:
    FrontGateway();
    ~FrontGateway();

    void StartGateway(const UnifiedConfig& cfg, AuthService* authService);
    void StopGateway();

    void UpdateWorldSnapshot(uint16_t state, uint16_t connections, const GAMESERVER_GAMESERVERINFO* gsInfo);
    void UpdateDynamicConfig(const UnifiedConfig& cfg);

    uint16_t GetActiveSessionCount() const;

    void Update() override;
    void SessionProc(ITZSession* pSession) override;
    void LogOut(ITZSession* pSession) override;

private:
    void SendPacket(ITZSession* pSession, BYTE* pMsg);
    void EnqueueFrontReply(const FrontLoginResponseData& resp);
    void DispatchLoginRequest(ITZSession* pSession, cFrontGatewayClient* pClient,
                              const char* userid, const char* userpw,
                              const char* macaddress, const char* blackbox,
                              int32_t accountStatus);

    static constexpr int kMaxFrontSessions = 200;

    ITZSessionFactory<cFrontGatewayClient> m_SF;
    AuthService*                           authService_ = nullptr;
    bool                                   started_ = false;
    uint16_t                               uniqueSeq_ = 1;
    uint8_t                                encrBuf_[65536] = {};
    uint8_t                                sendEncBuf_[65536] = {};

    mutable std::mutex         snapMutex_;
    UnifiedConfig              cfg_;
    UI16                       worldState_ = 2; // 2 = maintenance until GameServer completes DB init
    UI16                       worldConnections_ = 0;
    GAMESERVER_GAMESERVERINFO  gameServerInfo_{};

    std::mutex                        replyMutex_;
    std::deque<FrontLoginResponseData> replyQueue_;
};

} // namespace Unified
