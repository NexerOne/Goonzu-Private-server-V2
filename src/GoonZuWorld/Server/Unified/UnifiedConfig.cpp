#include "UnifiedConfig.h"

#include <bcrypt.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#pragma comment(lib, "bcrypt.lib")

namespace Unified {

namespace {

std::string ReadWholeFile(const char* path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        return "";
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

bool WriteFileAtomic(const char* path, const std::string& content) {
    std::string tmpPath = std::string(path) + ".tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return false;
        }
        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
        if (!ofs.good()) {
            return false;
        }
    }
    return MoveFileExA(tmpPath.c_str(), path, MOVEFILE_REPLACE_EXISTING) != 0;
}

class MiniJsonParser {
public:
    explicit MiniJsonParser(const std::string& src) : s_(src), pos_(0) {}

    void SkipWs() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\r' || s_[pos_] == '\n')) {
            ++pos_;
        }
    }

    bool Consume(char ch) {
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == ch) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool ParseString(std::string& out) {
        SkipWs();
        if (pos_ >= s_.size() || s_[pos_] != '"') {
            return false;
        }
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') {
                return true;
            }
            if (c == '\\' && pos_ < s_.size()) {
                char esc = s_[pos_++];
                switch (esc) {
                case '"':  out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/'); break;
                case 'b':  out.push_back('\b'); break;
                case 'f':  out.push_back('\f'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 't':  out.push_back('\t'); break;
                case 'u':
                    if (pos_ + 4 <= s_.size()) {
                        unsigned int code = 0;
                        for (int k = 0; k < 4; ++k) {
                            char h = s_[pos_++];
                            code <<= 4;
                            if (h >= '0' && h <= '9') code |= (h - '0');
                            else if (h >= 'a' && h <= 'f') code |= (h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') code |= (h - 'A' + 10);
                        }
                        if (code < 0x80) out.push_back(static_cast<char>(code));
                    }
                    break;
                default:
                    out.push_back(esc);
                    break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool ParseBool(bool& out) {
        SkipWs();
        if (s_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out = true;
            return true;
        }
        if (s_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out = false;
            return true;
        }
        return false;
    }

    bool ParseInt(int64_t& out) {
        SkipWs();
        size_t start = pos_;
        if (pos_ < s_.size() && (s_[pos_] == '-' || s_[pos_] == '+')) {
            ++pos_;
        }
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            ++pos_;
        }
        if (pos_ == start) {
            return false;
        }
        out = _atoi64(s_.substr(start, pos_ - start).c_str());
        return true;
    }

    bool SkipValue() {
        SkipWs();
        if (pos_ >= s_.size()) return false;
        char c = s_[pos_];
        if (c == '"') {
            std::string dummy;
            return ParseString(dummy);
        }
        if (c == '{') {
            ++pos_;
            if (Consume('}')) return true;
            while (pos_ < s_.size()) {
                std::string key;
                if (!ParseString(key) || !Consume(':') || !SkipValue()) return false;
                if (Consume('}')) return true;
                if (!Consume(',')) return false;
            }
            return false;
        }
        if (c == '[') {
            ++pos_;
            if (Consume(']')) return true;
            while (pos_ < s_.size()) {
                if (!SkipValue()) return false;
                if (Consume(']')) return true;
                if (!Consume(',')) return false;
            }
            return false;
        }
        if (c == 't' || c == 'f') {
            bool b = false;
            return ParseBool(b);
        }
        if (s_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            return true;
        }
        size_t start = pos_;
        while (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) ||
               s_[pos_] == '-' || s_[pos_] == '+' || s_[pos_] == '.' || s_[pos_] == 'e' || s_[pos_] == 'E')) {
            ++pos_;
        }
        return pos_ > start;
    }

    bool ParseDbObject(DbConnConfig& db) {
        if (!Consume('{')) return false;
        if (Consume('}')) return true;
        while (pos_ < s_.size()) {
            std::string key;
            if (!ParseString(key) || !Consume(':')) return false;
            if (key == "server") { if (!ParseString(db.server)) return false; }
            else if (key == "database") { if (!ParseString(db.database)) return false; }
            else if (key == "user") { if (!ParseString(db.user)) return false; }
            else if (key == "password") { if (!ParseString(db.password)) return false; }
            else if (key == "procedure") { if (!ParseString(db.procedure)) return false; }
            else if (key == "pool_size") {
                int64_t v = 4;
                if (!ParseInt(v)) return false;
                db.pool_size = static_cast<int>(v);
            } else {
                if (!SkipValue()) return false;
            }
            if (Consume('}')) return true;
            if (!Consume(',')) return false;
        }
        return false;
    }

    bool ParseVersionsArray(std::vector<uint32_t>& out) {
        if (!Consume('[')) return false;
        out.clear();
        if (Consume(']')) return true;
        while (pos_ < s_.size()) {
            int64_t v = 0;
            if (!ParseInt(v)) return false;
            if (v > 0) out.push_back(static_cast<uint32_t>(v));
            if (Consume(']')) return true;
            if (!Consume(',')) return false;
        }
        return false;
    }

    bool ParseRoot(UnifiedConfig& cfg) {
        if (!Consume('{')) return false;
        if (Consume('}')) return true;
        while (pos_ < s_.size()) {
            std::string key;
            if (!ParseString(key) || !Consume(':')) return false;
            if (key == "enabled") { if (!ParseBool(cfg.enabled)) return false; }
            else if (key == "world_id") { int64_t v = 1; if (!ParseInt(v)) return false; cfg.world_id = static_cast<uint16_t>(v); }
            else if (key == "world_name") { if (!ParseString(cfg.world_name)) return false; }
            else if (key == "world_open_date") { if (!ParseString(cfg.world_open_date)) return false; }
            else if (key == "server_id") { int64_t v = 100; if (!ParseInt(v)) return false; cfg.server_id = static_cast<int32_t>(v); }
            else if (key == "server_unique") { int64_t v = 1; if (!ParseInt(v)) return false; cfg.server_unique = static_cast<uint16_t>(v); }
            else if (key == "public_ip") { if (!ParseString(cfg.public_ip)) return false; }
            else if (key == "front_port") { int64_t v = 5700; if (!ParseInt(v)) return false; cfg.front_port = static_cast<uint16_t>(v); }
            else if (key == "game_port") { int64_t v = 4010; if (!ParseInt(v)) return false; cfg.game_port = static_cast<uint16_t>(v); }
            else if (key == "admin_bind") { if (!ParseString(cfg.admin_bind)) return false; }
            else if (key == "admin_port") { int64_t v = 9095; if (!ParseInt(v)) return false; cfg.admin_port = static_cast<uint16_t>(v); }
            else if (key == "admin_token") { if (!ParseString(cfg.admin_token)) return false; }
            else if (key == "gamedb_host") { if (!ParseString(cfg.gamedb_host)) return false; }
            else if (key == "gamedb_port") { int64_t v = 9001; if (!ParseInt(v)) return false; cfg.gamedb_port = static_cast<uint16_t>(v); }
            else if (key == "in_process_gamedb") { if (!ParseBool(cfg.in_process_gamedb)) return false; }
            else if (key == "service_area") { if (!ParseString(cfg.service_area)) return false; }
            else if (key == "service_mode") { if (!ParseString(cfg.service_mode)) return false; }
            else if (key == "notice_text") { if (!ParseString(cfg.notice_text)) return false; }
            else if (key == "versions") { if (!ParseVersionsArray(cfg.versions)) return false; }
            else if (key == "account_db") { if (!ParseDbObject(cfg.account_db)) return false; }
            else if (key == "game_db") { if (!ParseDbObject(cfg.game_db)) return false; }
            else if (key == "log_db") { if (!ParseDbObject(cfg.log_db)) return false; }
            else { if (!SkipValue()) return false; }

            if (Consume('}')) return true;
            if (!Consume(',')) return false;
        }
        return false;
    }

private:
    const std::string& s_;
    size_t pos_;
};

std::string SerializeDb(const DbConnConfig& db) {
    std::ostringstream oss;
    oss << "{\n"
        << "    \"server\": \"" << EscapeJsonString(db.server) << "\",\n"
        << "    \"database\": \"" << EscapeJsonString(db.database) << "\",\n"
        << "    \"user\": \"" << EscapeJsonString(db.user) << "\",\n"
        << "    \"password\": \"" << EscapeJsonString(db.password) << "\",\n"
        << "    \"procedure\": \"" << EscapeJsonString(db.procedure) << "\",\n"
        << "    \"pool_size\": " << db.pool_size << "\n"
        << "  }";
    return oss.str();
}

std::string SerializeUnifiedConfig(const UnifiedConfig& cfg) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"enabled\": " << (cfg.enabled ? "true" : "false") << ",\n"
        << "  \"world_id\": " << cfg.world_id << ",\n"
        << "  \"world_name\": \"" << EscapeJsonString(cfg.world_name) << "\",\n"
        << "  \"world_open_date\": \"" << EscapeJsonString(cfg.world_open_date) << "\",\n"
        << "  \"server_id\": " << cfg.server_id << ",\n"
        << "  \"server_unique\": " << cfg.server_unique << ",\n"
        << "  \"public_ip\": \"" << EscapeJsonString(cfg.public_ip) << "\",\n"
        << "  \"front_port\": " << cfg.front_port << ",\n"
        << "  \"game_port\": " << cfg.game_port << ",\n"
        << "  \"admin_bind\": \"" << EscapeJsonString(cfg.admin_bind) << "\",\n"
        << "  \"admin_port\": " << cfg.admin_port << ",\n"
        << "  \"admin_token\": \"" << EscapeJsonString(cfg.admin_token) << "\",\n"
        << "  \"gamedb_host\": \"" << EscapeJsonString(cfg.gamedb_host) << "\",\n"
        << "  \"gamedb_port\": " << cfg.gamedb_port << ",\n"
        << "  \"in_process_gamedb\": " << (cfg.in_process_gamedb ? "true" : "false") << ",\n"
        << "  \"service_area\": \"" << EscapeJsonString(cfg.service_area) << "\",\n"
        << "  \"service_mode\": \"" << EscapeJsonString(cfg.service_mode) << "\",\n"
        << "  \"notice_text\": \"" << EscapeJsonString(cfg.notice_text) << "\",\n"
        << "  \"versions\": [";
    for (size_t i = 0; i < cfg.versions.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << cfg.versions[i];
    }
    oss << "],\n"
        << "  \"account_db\": " << SerializeDb(cfg.account_db) << ",\n"
        << "  \"game_db\": " << SerializeDb(cfg.game_db) << ",\n"
        << "  \"log_db\": " << SerializeDb(cfg.log_db) << "\n"
        << "}\n";
    return oss.str();
}

} // namespace

bool GenerateRandomBytes(uint8_t* outBuf, size_t len) {
    if (!outBuf || len == 0) return false;
    if (BCryptGenRandom(NULL, outBuf, static_cast<ULONG>(len), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0) {
        return true;
    }
    return false;
}

std::string GenerateRandomHexToken(size_t numBytes) {
    static const char kHex[] = "0123456789abcdef";
    std::vector<uint8_t> buf(numBytes, 0);
    if (!GenerateRandomBytes(buf.data(), buf.size())) {
        return "";
    }
    std::string out;
    out.reserve(numBytes * 2);
    for (uint8_t b : buf) {
        out.push_back(kHex[(b >> 4) & 0x0F]);
        out.push_back(kHex[b & 0x0F]);
    }
    return out;
}

bool ConstantTimeEquals(const std::string& a, const std::string& b) {
    if (a.size() != b.size() || a.empty()) {
        return false;
    }
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    }
    return diff == 0;
}

std::string EscapeJsonString(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char c : input) {
        switch (c) {
        case '"':  out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                _snprintf_s(buf, sizeof(buf), _TRUNCATE, "\\u%04x", static_cast<unsigned int>(c));
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    return out;
}

bool LoadUnifiedConfig(const char* path, UnifiedConfig& out, std::string* errMsg) {
    std::string raw = ReadWholeFile(path);
    if (raw.empty()) {
        if (errMsg) *errMsg = "UnifiedServer.json missing or empty";
        return false;
    }
    UnifiedConfig parsed;
    parsed.account_db.database = "GZAccountDB";
    parsed.game_db.database = "GoonzuSpecial01";
    parsed.log_db.database = "GameLog";

    MiniJsonParser parser(raw);
    if (!parser.ParseRoot(parsed)) {
        if (errMsg) *errMsg = "Failed to parse UnifiedServer.json";
        return false;
    }

    if (parsed.world_id == 0 || parsed.world_id == 11) {
        parsed.world_id = 1;
    }
    if (parsed.account_db.pool_size < 1) parsed.account_db.pool_size = 1;
    if (parsed.account_db.pool_size > 10) parsed.account_db.pool_size = 10;
    if (parsed.admin_bind.empty()) parsed.admin_bind = "127.0.0.1";

    if (parsed.admin_token.empty()) {
        parsed.admin_token = GenerateRandomHexToken(32);
        if (!parsed.admin_token.empty()) {
            WriteFileAtomic(path, SerializeUnifiedConfig(parsed));
        }
    }

    out = parsed;
    return true;
}

} // namespace Unified
