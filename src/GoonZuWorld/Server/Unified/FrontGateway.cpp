#include "FrontGateway.h"

#include "ITZEncrypt.h"
#include "ITZListen.h"
#include "ITZNetIOCP.h"
#include "ITZRecvBuffer.h"
#include "ITZSendBuffer.h"
#include "ITZSession.h"
#include "ITZSessionManager.h"

#include <cstdio>
#include <cstdlib>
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

cFrontGatewayClient::cFrontGatewayClient() {
    InitializeCriticalSection(&m_cs);
}

cFrontGatewayClient::~cFrontGatewayClient() {
    DeleteCriticalSection(&m_cs);
}

void cFrontGatewayClient::Init() {
    EnterCriticalSection(&m_cs);
    m_usUnique = 0;
    m_bKeyExchangeDone = false;
    m_dwLastTick = GetTickCount();
    m_dwRefreshTick = m_dwLastTick - 5000;
    LeaveCriticalSection(&m_cs);

    sResponse_SecretKey sendMsg{};
    sendMsg.packetHeader.usCmd = FRONTMSG_RESPONSE_SECRETKEY;
    sendMsg.packetHeader.usSize = sizeof(sendMsg);

    uint8_t rnd[2] = {0, 0};
    if (GenerateRandomBytes(rnd, sizeof(rnd))) {
        sendMsg.ucKey1 = rnd[0];
        sendMsg.ucKey2 = rnd[1];
    } else {
        sendMsg.ucKey1 = static_cast<UI08>(rand());
        sendMsg.ucKey2 = static_cast<UI08>(rand());
    }

    if (GetSession() && GetSession()->GetEncrypt() && GetSendBuffer()) {
        GetSession()->GetEncrypt()->SetKey(sendMsg.ucKey1, sendMsg.ucKey2);
        if (!GetSession()->GetEncrypt()->BeginEphemeralEcdh(sendMsg.ucServerPubKey, sendMsg.ucServerNonce)) {
            GetSession()->CloseSocket();
            return;
        }
        sendMsg.usCryptoVersion = ITZ_CRYPTO_VERSION_AES256GCM;
        GetSendBuffer()->Write(reinterpret_cast<BYTE*>(&sendMsg));
    }
}

void cFrontGatewayClient::Close() {
    EnterCriticalSection(&m_cs);
    m_usUnique = 0;
    m_bKeyExchangeDone = false;
    LeaveCriticalSection(&m_cs);
}

FrontGateway::FrontGateway() {
    memset(&gameServerInfo_, 0, sizeof(gameServerInfo_));
}

FrontGateway::~FrontGateway() {
    StopGateway();
}

void FrontGateway::StartGateway(const UnifiedConfig& cfg, AuthService* authService) {
    if (started_) {
        return;
    }
    {
        std::lock_guard<std::mutex> lk(snapMutex_);
        cfg_ = cfg;
    }
    authService_ = authService;

    m_SF.CreateFactory(GetSessionManager(), kMaxFrontSessions, 200 * 1000, 200 * 1000);
    GetNetIOCP()->CreateIOCP(GetSessionManager(), 1);
    // Public gateway listens on INADDR_ANY for client connections
    GetListen()->CreateListen(GetSessionManager(), cfg.front_port);
    SetFPS(200);
    CreateThread();
    GetListen()->Start();
    started_ = true;

    printf("[Unified::FrontGateway] Listening on 0.0.0.0:%u (public gateway)\n", cfg.front_port);
}

void FrontGateway::StopGateway() {
    if (!started_) {
        return;
    }
    started_ = false;
    if (GetListen()) {
        GetListen()->Close();
    }
    Destroy();
    std::lock_guard<std::mutex> lk(replyMutex_);
    replyQueue_.clear();
}

void FrontGateway::UpdateWorldSnapshot(uint16_t state, uint16_t connections, const GAMESERVER_GAMESERVERINFO* gsInfo) {
    std::lock_guard<std::mutex> lk(snapMutex_);
    worldState_ = state;
    worldConnections_ = connections;
    if (gsInfo) {
        gameServerInfo_ = *gsInfo;
    }
}

void FrontGateway::UpdateDynamicConfig(const UnifiedConfig& cfg) {
    std::lock_guard<std::mutex> lk(snapMutex_);
    cfg_.public_ip = cfg.public_ip;
    cfg_.world_name = cfg.world_name;
    cfg_.world_open_date = cfg.world_open_date;
    cfg_.notice_text = cfg.notice_text;
    cfg_.versions = cfg.versions;
}

uint16_t FrontGateway::GetActiveSessionCount() const {
    if (!started_) return 0;
    auto* sm = const_cast<FrontGateway*>(this)->GetSessionManager();
    return sm ? static_cast<uint16_t>(sm->GetActiveSessionCount()) : 0;
}

void FrontGateway::LogOut(ITZSession* /*pSession*/) {
}

void FrontGateway::EnqueueFrontReply(const FrontLoginResponseData& resp) {
    std::lock_guard<std::mutex> lk(replyMutex_);
    replyQueue_.push_back(resp);
}

void FrontGateway::DispatchLoginRequest(ITZSession* pSession, cFrontGatewayClient* pClient,
                                        const char* userid, const char* userpw,
                                        const char* macaddress, const char* blackbox,
                                        int32_t accountStatus) {
    if (!authService_) {
        return;
    }

    UI16 packetUnique = 0;
    EnterCriticalSection(&pClient->m_cs);
    if (++uniqueSeq_ == 0) uniqueSeq_ = 1;
    packetUnique = uniqueSeq_;
    pClient->m_usUnique = packetUnique;
    LeaveCriticalSection(&pClient->m_cs);

    FrontLoginJob job;
    job.usPacketUnique = packetUnique;
    job.usFrontCharID = static_cast<uint16_t>(pClient->GetCharID());
    job.accountStatus = accountStatus;
    CopySafe(job.userid, userid);
    CopySafe(job.userpw, userpw);
    CopySafe(job.userIP, pSession->m_szIP);
    CopySafe(job.macaddress, macaddress);
    CopySafe(job.blackbox, blackbox);

    authService_->SubmitFrontLogin(job, [this](const FrontLoginResponseData& resp) {
        EnqueueFrontReply(resp);
    });
    SecureZeroMemory(&job, sizeof(job));
}

void FrontGateway::SendPacket(ITZSession* pSession, BYTE* pMsg) {
    if (!pSession || !pSession->GetSendBuffer() || !pMsg) return;
    if (pSession->GetEncrypt2() && pSession->GetEncrypt2()->IsAesGcmActive()) {
        pSession->GetEncrypt2()->Encode(reinterpret_cast<UI08*>(pMsg), sendEncBuf_);
        if (*reinterpret_cast<UI16*>(sendEncBuf_) > 0) {
            pSession->GetSendBuffer()->Write(sendEncBuf_);
        }
        return;
    }
    pSession->GetSendBuffer()->Write(pMsg);
}

void FrontGateway::Update() {
    std::deque<FrontLoginResponseData> local;
    {
        std::lock_guard<std::mutex> lk(replyMutex_);
        local.swap(replyQueue_);
    }

    for (const auto& resp : local) {
        cFrontGatewayClient* pClient = m_SF.GetPerson(resp.usFrontCharID);
        if (!pClient || !pClient->GetSession()) continue;
        if (pClient->GetSession()->GetState() != SESSION_STATE_ESTABLISHED) continue;

        UI16 currentUnique = 0;
        EnterCriticalSection(&pClient->m_cs);
        currentUnique = pClient->m_usUnique;
        LeaveCriticalSection(&pClient->m_cs);

        if (currentUnique != resp.usPacketUnique) {
            continue;
        }

        sResponse_LogIn sendMsg{};
        sendMsg.packetHeader.usSize = sizeof(sendMsg);
        sendMsg.packetHeader.usCmd = FRONTMSG_RESPONSE_LOGIN;
        sendMsg.usResult = resp.usResult;
        sendMsg.siAuthKey = resp.siAuthKey;
        CopySafe(sendMsg.userid, resp.userid);
        sendMsg.siGameMasterLevel = resp.siGameMasterLevel;
        sendMsg.siBlockMode = resp.siBlockMode;
        sendMsg.siBlockYear = resp.siBlockYear;
        sendMsg.siBlockMonth = resp.siBlockMonth;
        sendMsg.siBlockDay = resp.siBlockDay;
        sendMsg.siBlockHour = resp.siBlockHour;
        sendMsg.siBlockMinute = resp.siBlockMin;
        CopySafe(sendMsg.szBlockReason, resp.szBlockReason);
        sendMsg.bAlreadyMakeCharSwitch = resp.bAlreadyMakeCharSwitch;
        CopySafe(sendMsg.szServerName, resp.szServerName);
        sendMsg.siAccountStatus = resp.siAccountStatus;
        sendMsg.m_uiRealAge = resp.uiRealAge;

        SendPacket(pClient->GetSession(), reinterpret_cast<BYTE*>(&sendMsg));
    }
}

void FrontGateway::SessionProc(ITZSession* pSession) {
    cFrontGatewayClient* pClient = static_cast<cFrontGatewayClient*>(pSession->GetPerson());
    if (!pClient) return;

    DWORD now = GetTickCount();
    if (pClient->m_bKeyExchangeDone && (now - pClient->m_dwRefreshTick >= 1000)) {
        pClient->m_dwRefreshTick = now;

        sNotify_WorldRefreshAll refreshMsg{};
        refreshMsg.packetHeader.usCmd = FRONTMSG_NOTIFY_WORLDREFRESHALL;
        refreshMsg.usCount = 1;
        {
            std::lock_guard<std::mutex> lk(snapMutex_);
            refreshMsg.refreshinfo[0].worldId = cfg_.world_id;
            refreshMsg.refreshinfo[0].state = worldState_;
            refreshMsg.refreshinfo[0].currentConnections = worldConnections_;
        }
        refreshMsg.packetHeader.usSize =
            static_cast<UI16>(sizeof(sPacketHeader) + sizeof(UI16) + sizeof(GAMESERVER_REFRESHINFO));

        SendPacket(pSession, reinterpret_cast<BYTE*>(&refreshMsg));
    }

    if (now - pClient->m_dwLastTick >= 3 * 60 * 1000) {
        pSession->CloseSocket();
        return;
    }

    sPacketHeader* pPacket = reinterpret_cast<sPacketHeader*>(pSession->GetRecvBuffer()->GetFirstPacket());
    if (!pPacket) {
        return;
    }

    if (!pClient->m_bKeyExchangeDone) {
        if (pPacket->usCmd == FRONTMSG_REQUEST_PINGTEST) {
            pClient->m_dwLastTick = now;
            if (pPacket->usSize == sizeof(sRequest_PingTest)) {
                auto* req = reinterpret_cast<sRequest_PingTest*>(pPacket);
                sResponse_PingTest resp{};
                resp.packetHeader.usCmd = FRONTMSG_RESPONSE_PINGTEST;
                resp.packetHeader.usSize = sizeof(resp);
                resp.m_uiIDCType = req->m_uiIDCType;
                resp.m_siFrontServerIndex = req->m_siFrontServerIndex;
                SendPacket(pSession, reinterpret_cast<BYTE*>(&resp));
            }
            pSession->GetRecvBuffer()->RemoveFirstPacket();
            return;
        }

        if (pPacket->usCmd != FRONTMSG_REQUEST_KEYEXCHANGE || pPacket->usSize != sizeof(sRequest_KeyExchange)) {
            pSession->CloseSocket();
            return;
        }

        const auto* req = reinterpret_cast<const sRequest_KeyExchange*>(pPacket);
        if (req->usCryptoVersion != ITZ_CRYPTO_VERSION_AES256GCM ||
            !pSession->GetEncrypt()->CompleteEphemeralEcdh(
                req->ucClientPubKey, req->ucClientNonce, TRUE, "luminary-front-v1", pSession->GetEncrypt2())) {
            pSession->CloseSocket();
            return;
        }

        pClient->m_bKeyExchangeDone = true;
        pClient->m_dwLastTick = now;
        pSession->GetRecvBuffer()->RemoveFirstPacket();
        return;
    }

    if (pSession->GetEncrypt()->Decode(reinterpret_cast<UI08*>(pPacket), encrBuf_) == FALSE) {
        pSession->CloseSocket();
        return;
    }
    pClient->m_dwLastTick = now;
    pPacket = reinterpret_cast<sPacketHeader*>(encrBuf_);

    if (pPacket->usCmd == FRONTMSG_REQUEST_KEYEXCHANGE) {
        pSession->CloseSocket();
        return;
    }

    switch (pPacket->usCmd) {
    case FRONTMSG_REQUEST_PINGTEST: {
        if (pPacket->usSize == sizeof(sRequest_PingTest)) {
            auto* req = reinterpret_cast<sRequest_PingTest*>(pPacket);
            sResponse_PingTest resp{};
            resp.packetHeader.usCmd = FRONTMSG_RESPONSE_PINGTEST;
            resp.packetHeader.usSize = sizeof(resp);
            resp.m_uiIDCType = req->m_uiIDCType;
            resp.m_siFrontServerIndex = req->m_siFrontServerIndex;
            SendPacket(pSession, reinterpret_cast<BYTE*>(&resp));
        }
        break;
    }

    case FRONTMSG_REQUEST_LOGIN: {
        if (pPacket->usSize != sizeof(sRequest_LogIn)) {
            pSession->CloseSocket();
            return;
        }
        auto* req = reinterpret_cast<sRequest_LogIn*>(pPacket);
        req->userid[sizeof(req->userid) - 1] = '\0';
        req->userpw[sizeof(req->userpw) - 1] = '\0';
        req->macaddress[sizeof(req->macaddress) - 1] = '\0';
        DispatchLoginRequest(pSession, pClient, req->userid, req->userpw, req->macaddress, "", 0);
        break;
    }

    case FRONTMSG_REQUEST_ENGLISH_LOGIN: {
        if (pPacket->usSize != sizeof(sRequest_English_LogIn)) {
            pSession->CloseSocket();
            return;
        }
        auto* req = reinterpret_cast<sRequest_English_LogIn*>(pPacket);
        req->userid[sizeof(req->userid) - 1] = '\0';
        req->userpw[sizeof(req->userpw) - 1] = '\0';
        req->macaddress[sizeof(req->macaddress) - 1] = '\0';
        req->Blackbox[sizeof(req->Blackbox) - 1] = '\0';
        DispatchLoginRequest(pSession, pClient, req->userid, req->userpw, req->macaddress, req->Blackbox, 200);
        break;
    }

    case FRONTMSG_REQUEST_NOTICE: {
        if (pPacket->usSize != sizeof(sRequest_Notice)) {
            pSession->CloseSocket();
            return;
        }
        sResponse_Notice resp{};
        resp.packetHeader.usCmd = FRONTMSG_RESPONSE_NOTICE;
        std::string notice;
        {
            std::lock_guard<std::mutex> lk(snapMutex_);
            notice = cfg_.notice_text;
        }
        CopySafe(resp.text, notice.c_str());
        size_t textLen = strlen(resp.text) + 1;
        if (textLen < 16) textLen = 16;
        if (textLen > sizeof(resp.text)) textLen = sizeof(resp.text);
        resp.packetHeader.usSize = static_cast<UI16>(sizeof(sPacketHeader) + textLen);
        SendPacket(pSession, reinterpret_cast<BYTE*>(&resp));
        break;
    }

    case FRONTMSG_REQUEST_WORLDLIST: {
        if (pPacket->usSize != sizeof(sRequest_WorldList)) {
            pSession->CloseSocket();
            return;
        }
        sResponse_WorldList resp{};
        resp.packetHeader.usCmd = FRONTMSG_RESPONSE_WORLDLIST;
        resp.usCount = 1;
        {
            std::lock_guard<std::mutex> lk(snapMutex_);
            WORLDINFO& w = resp.worldinfo[0];
            w.baseinfo.worldId = cfg_.world_id;
            CopySafe(w.baseinfo.worldname, cfg_.world_name.c_str());
            w.baseinfo.siServerID = cfg_.server_id;
            CopySafe(w.baseinfo.gameserverip, cfg_.public_ip.c_str());
            w.baseinfo.gameserverport = cfg_.game_port;
            CopySafe(w.baseinfo.opendate, cfg_.world_open_date.c_str());
            CopySafe(w.baseinfo.shortmessage, "");

            w.refreshinfo.worldId = cfg_.world_id;
            w.refreshinfo.state = worldState_;
            w.refreshinfo.currentConnections = worldConnections_;

            w.gameserverinfo = gameServerInfo_;
        }
        resp.packetHeader.usSize =
            static_cast<UI16>(sizeof(sPacketHeader) + sizeof(UI16) + sizeof(WORLDINFO));
        SendPacket(pSession, reinterpret_cast<BYTE*>(&resp));
        break;
    }

    case FRONTMSG_REQUEST_PATCHINFO: {
        if (pPacket->usSize != sizeof(sRequest_PatchInfo)) {
            pSession->CloseSocket();
            return;
        }
        auto* req = reinterpret_cast<sRequest_PatchInfo*>(pPacket);
        sResponse_PatchInfo resp{};
        resp.packetHeader.usCmd = FRONTMSG_RESPONSE_PATCHINFO;
        resp.packetHeader.usSize = sizeof(resp);
        resp.usPort = 21;
        resp.usPort_2 = 21;

        UI32 count = 0;
        {
            std::lock_guard<std::mutex> lk(snapMutex_);
            for (uint32_t v : cfg_.versions) {
                if (v > req->uiCurrentVersion && count < 99) {
                    resp.uiVersionHistory[count++] = v;
                }
            }
        }
        resp.uiCount = count;
        SendPacket(pSession, reinterpret_cast<BYTE*>(&resp));
        break;
    }

    case FRONTMSG_REQUEST_JOINGAME: {
        sResponse_JoinGame resp{};
        resp.packetHeader.usCmd = FRONTMSG_RESPONSE_JOINGAME;
        resp.packetHeader.usSize = sizeof(resp);
        resp.siResult = 0;
        SendPacket(pSession, reinterpret_cast<BYTE*>(&resp));
        break;
    }

    case FRONTMSG_HEARTBEAT:
        break;

    default:
        break;
    }

    pSession->GetRecvBuffer()->RemoveFirstPacket();
}

} // namespace Unified
