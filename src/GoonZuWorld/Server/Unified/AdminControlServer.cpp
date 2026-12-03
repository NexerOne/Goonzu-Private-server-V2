#include "AdminControlServer.h"

#include <ws2tcpip.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <sstream>

namespace Unified {

namespace {

std::string ToLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string TrimAscii(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

bool ExtractJsonStringField(const std::string& body, const char* fieldName, std::string& outVal) {
    std::string key = std::string("\"") + fieldName + "\"";
    size_t kpos = body.find(key);
    if (kpos == std::string::npos) return false;
    size_t colon = body.find(':', kpos + key.size());
    if (colon == std::string::npos) return false;
    size_t q1 = body.find('"', colon + 1);
    if (q1 == std::string::npos) return false;
    outVal.clear();
    for (size_t i = q1 + 1; i < body.size(); ++i) {
        char c = body[i];
        if (c == '"') return true;
        if (c == '\\' && i + 1 < body.size()) {
            char esc = body[++i];
            switch (esc) {
            case '"':  outVal.push_back('"'); break;
            case '\\': outVal.push_back('\\'); break;
            case '/':  outVal.push_back('/'); break;
            case 'n':  outVal.push_back('\n'); break;
            case 'r':  outVal.push_back('\r'); break;
            case 't':  outVal.push_back('\t'); break;
            default:   outVal.push_back(esc); break;
            }
        } else {
            outVal.push_back(c);
        }
    }
    return false;
}

void SendHttpJson(SOCKET sock, int status, const char* statusText, const std::string& jsonBody) {
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << " " << statusText << "\r\n"
        << "Content-Type: application/json; charset=utf-8\r\n"
        << "Content-Length: " << jsonBody.size() << "\r\n"
        << "Cache-Control: no-store\r\n"
        << "Connection: close\r\n\r\n"
        << jsonBody;
    std::string wire = oss.str();
    size_t sent = 0;
    while (sent < wire.size()) {
        int rc = send(sock, wire.data() + sent, static_cast<int>(wire.size() - sent), 0);
        if (rc <= 0) break;
        sent += static_cast<size_t>(rc);
    }
}

} // namespace

AdminControlServer::~AdminControlServer() {
    Stop();
}

bool AdminControlServer::Start(const std::string& bindIP,
                               uint16_t port,
                               const std::string& bearerToken,
                               ReloadConfigFn reloadFn,
                               ShutdownFn shutdownFn) {
    Stop();

    if (bearerToken.empty()) {
        printf("[Unified::AdminControlServer] Refusing to start without admin_token\n");
        return false;
    }

    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);

    bindIP_ = bindIP.empty() ? "127.0.0.1" : bindIP;
    port_ = port;
    token_ = bearerToken;
    reloadFn_ = std::move(reloadFn);
    shutdownFn_ = std::move(shutdownFn);

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        printf("[Unified::AdminControlServer] socket() failed: %d\n", WSAGetLastError());
        return false;
    }

    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    unsigned long ipAddr = inet_addr(bindIP_.c_str());
    addr.sin_addr.s_addr = (ipAddr != INADDR_NONE) ? ipAddr : htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port_);

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        printf("[Unified::AdminControlServer] bind(%s:%u) failed: %d\n",
               bindIP_.c_str(), port_, WSAGetLastError());
        closesocket(s);
        return false;
    }

    if (listen(s, 32) == SOCKET_ERROR) {
        printf("[Unified::AdminControlServer] listen() failed: %d\n", WSAGetLastError());
        closesocket(s);
        return false;
    }

    listenSock_ = s;
    running_.store(true);
    acceptThread_ = std::thread(&AdminControlServer::AcceptLoop, this);
    printf("[Unified::AdminControlServer] Listening strictly on http://%s:%u (Bearer auth required)\n",
           bindIP_.c_str(), port_);
    return true;
}

void AdminControlServer::Stop() {
    running_.store(false);
    if (listenSock_ != INVALID_SOCKET) {
        closesocket(listenSock_);
        listenSock_ = INVALID_SOCKET;
    }
    if (acceptThread_.joinable()) {
        acceptThread_.join();
    }
    std::lock_guard<std::mutex> lk(gmMutex_);
    while (!gmQueue_.empty()) {
        auto p = gmQueue_.front();
        gmQueue_.pop_front();
        std::lock_guard<std::mutex> plk(p->mtx);
        p->done = true;
        p->result = false;
        p->cv.notify_all();
    }
}

void AdminControlServer::UpdateMetrics(const LiveMetricsSnapshot& snap) {
    std::lock_guard<std::mutex> lk(metricsMutex_);
    metrics_ = snap;
}

void AdminControlServer::DrainGMOrders(const std::function<bool(const char*)>& execFn) {
    std::deque<std::shared_ptr<PendingGMOrder>> batch;
    {
        std::lock_guard<std::mutex> lk(gmMutex_);
        if (gmQueue_.empty()) return;
        batch.swap(gmQueue_);
    }

    for (auto& item : batch) {
        bool ok = execFn ? execFn(item->order.c_str()) : false;
        {
            std::lock_guard<std::mutex> plk(item->mtx);
            item->done = true;
            item->result = ok;
        }
        item->cv.notify_all();
    }
}

bool AdminControlServer::VerifyBearerHeader(const std::string& headers) const {
    std::istringstream iss(headers);
    std::string line;
    while (std::getline(iss, line)) {
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string name = ToLowerAscii(TrimAscii(line.substr(0, colon)));
        if (name != "authorization") continue;
        std::string val = TrimAscii(line.substr(colon + 1));
        if (val.size() < 7) return false;
        if (ToLowerAscii(val.substr(0, 7)) != "bearer ") return false;
        std::string presented = TrimAscii(val.substr(7));
        return ConstantTimeEquals(presented, token_);
    }
    return false;
}

void AdminControlServer::AcceptLoop() {
    while (running_.load()) {
        SOCKET c = accept(listenSock_, nullptr, nullptr);
        if (c == INVALID_SOCKET) {
            if (!running_.load()) break;
            Sleep(10);
            continue;
        }
        HandleClient(c);
        closesocket(c);
    }
}

void AdminControlServer::HandleClient(SOCKET clientSock) {
    DWORD timeoutMs = 2000;
    setsockopt(clientSock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
    setsockopt(clientSock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));

    std::string req;
    char buf[4096];
    size_t hdrEnd = std::string::npos;
    size_t contentLen = 0;

    while (req.size() < 65536) {
        int n = recv(clientSock, buf, sizeof(buf), 0);
        if (n <= 0) break;
        req.append(buf, static_cast<size_t>(n));

        if (hdrEnd == std::string::npos) {
            hdrEnd = req.find("\r\n\r\n");
            if (hdrEnd != std::string::npos) {
                std::string hdrLower = ToLowerAscii(req.substr(0, hdrEnd));
                size_t clPos = hdrLower.find("content-length:");
                if (clPos != std::string::npos) {
                    contentLen = static_cast<size_t>(atoi(hdrLower.c_str() + clPos + 15));
                    if (contentLen > 32768) contentLen = 32768;
                }
            }
        }
        if (hdrEnd != std::string::npos && req.size() >= hdrEnd + 4 + contentLen) {
            break;
        }
    }

    if (hdrEnd == std::string::npos) {
        SendHttpJson(clientSock, 400, "Bad Request", "{\"ok\":false,\"error\":\"Malformed HTTP request\"}");
        return;
    }

    std::string head = req.substr(0, hdrEnd);
    std::string body = (req.size() > hdrEnd + 4) ? req.substr(hdrEnd + 4, contentLen) : "";

    size_t lineEnd = head.find("\r\n");
    std::string reqLine = (lineEnd == std::string::npos) ? head : head.substr(0, lineEnd);
    std::string headers = (lineEnd == std::string::npos) ? "" : head.substr(lineEnd + 2);

    std::istringstream rl(reqLine);
    std::string method, target;
    rl >> method >> target;
    size_t qpos = target.find('?');
    if (qpos != std::string::npos) target.resize(qpos);

    if (!VerifyBearerHeader(headers)) {
        SendHttpJson(clientSock, 401, "Unauthorized", "{\"ok\":false,\"error\":\"Unauthorized\"}");
        return;
    }

    if (method == "GET" && target == "/v1/health") {
        LiveMetricsSnapshot snap;
        {
            std::lock_guard<std::mutex> lk(metricsMutex_);
            snap = metrics_;
        }
        std::ostringstream oss;
        oss << "{"
            << "\"ok\":true,"
            << "\"arch\":\"" << (sizeof(void*) == 8 ? "x64" : "x86") << "\","
            << "\"unified_mode\":true,"
            << "\"connected\":true,"
            << "\"pid\":" << GetCurrentProcessId() << ","
            << "\"world_id\":" << snap.world_id << ","
            << "\"server_id\":" << snap.server_id << ","
            << "\"fps\":" << snap.fps << ","
            << "\"user_num\":" << snap.user_num << ","
            << "\"max_user_num\":" << snap.max_user_num << ","
            << "\"npc_num\":" << snap.npc_num << ","
            << "\"db_latency\":" << snap.db_latency << ","
            << "\"db_init_complete\":" << (snap.db_init_complete ? "true" : "false") << ","
            << "\"maintenance_state\":" << snap.maintenance_state << ","
            << "\"front_gateway_ok\":" << (snap.front_gateway_ok ? "true" : "false") << ","
            << "\"auth_db_ok\":" << (snap.auth_db_ok ? "true" : "false") << ","
            << "\"game_db_ok\":" << (snap.game_db_ok ? "true" : "false") << ","
            << "\"in_process_gamedb\":" << (snap.in_process_gamedb ? "true" : "false") << ","
            << "\"db_queue_depth\":" << snap.db_queue_depth << ","
            << "\"db_requests_total\":" << snap.db_requests_total << ","
            << "\"db_responses_total\":" << snap.db_responses_total << ","
            << "\"front_sessions\":" << snap.front_sessions << ","
            << "\"pending_auth_tickets\":" << snap.pending_auth_tickets << ","
            << "\"frame\":" << snap.frame
            << "}";
        SendHttpJson(clientSock, 200, "OK", oss.str());
        return;
    }

    if (method == "POST" && target == "/v1/gm-order") {
        std::string order;
        if (!ExtractJsonStringField(body, "order", order) || order.empty()) {
            SendHttpJson(clientSock, 400, "Bad Request", "{\"ok\":false,\"error\":\"Missing order field\"}");
            return;
        }
        auto pending = std::make_shared<PendingGMOrder>();
        pending->order = order;
        {
            std::lock_guard<std::mutex> lk(gmMutex_);
            gmQueue_.push_back(pending);
        }

        std::unique_lock<std::mutex> plk(pending->mtx);
        bool finished = pending->cv.wait_for(plk, std::chrono::milliseconds(3000), [&pending]() {
            return pending->done;
        });

        std::ostringstream oss;
        if (finished) {
            oss << "{\"ok\":true,\"executed\":true,\"result\":" << (pending->result ? "true" : "false")
                << ",\"order\":\"" << EscapeJsonString(order) << "\"}";
            SendHttpJson(clientSock, 200, "OK", oss.str());
        } else {
            oss << "{\"ok\":false,\"executed\":false,\"error\":\"Simulation thread timed out executing GM order\"}";
            SendHttpJson(clientSock, 504, "Gateway Timeout", oss.str());
        }
        return;
    }

    if (method == "POST" && target == "/v1/reload-config") {
        std::string err;
        bool ok = reloadFn_ ? reloadFn_(err) : false;
        if (ok) {
            SendHttpJson(clientSock, 200, "OK", "{\"ok\":true,\"message\":\"UnifiedServer.json reloaded\"}");
        } else {
            std::ostringstream oss;
            oss << "{\"ok\":false,\"error\":\"" << EscapeJsonString(err) << "\"}";
            SendHttpJson(clientSock, 500, "Internal Server Error", oss.str());
        }
        return;
    }

    if (method == "POST" && target == "/v1/shutdown") {
        if (shutdownFn_) shutdownFn_();
        SendHttpJson(clientSock, 200, "OK", "{\"ok\":true,\"message\":\"Graceful shutdown signaled\"}");
        return;
    }

    SendHttpJson(clientSock, 404, "Not Found", "{\"ok\":false,\"error\":\"Unknown admin route\"}");
}

} // namespace Unified
