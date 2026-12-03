#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace Unified {

struct DbConnConfig {
    std::string server   = ".\\SQLEXPRESS";
    std::string database;
    std::string user     = "GZServer";
    std::string password;
    std::string procedure = "rsp_LogInsert";
    int         pool_size = 4;
};

struct UnifiedConfig {
    bool                 enabled = false;
    uint16_t             world_id = 1;
    std::string          world_name = "Global";
    std::string          world_open_date = "2026-01-01";
    int32_t              server_id = 100;
    uint16_t             server_unique = 1;
    std::string          public_ip = "127.0.0.1";
    uint16_t             front_port = 5700;
    uint16_t             game_port = 4010;
    std::string          admin_bind = "127.0.0.1";
    uint16_t             admin_port = 9095;
    std::string          admin_token;
    std::string          gamedb_host = "127.0.0.1";
    uint16_t             gamedb_port = 9001;
    bool                 in_process_gamedb = true;
    std::string          service_area = "ENGLISH";
    std::string          service_mode = "REAL";
    std::string          notice_text;
    std::vector<uint32_t> versions;
    DbConnConfig         account_db;
    DbConnConfig         game_db;
    DbConnConfig         log_db;
};

/// Generate cryptographically random hex string (2 * numBytes chars).
std::string GenerateRandomHexToken(size_t numBytes);

/// Generate cryptographically random bytes via BCryptGenRandom (fallback safe).
bool GenerateRandomBytes(uint8_t* outBuf, size_t len);

/// Constant-time string comparison for Bearer token verification.
bool ConstantTimeEquals(const std::string& a, const std::string& b);

/// Load UnifiedServer.json config. Auto-provisions admin_token if empty and persists it.
bool LoadUnifiedConfig(const char* path, UnifiedConfig& out, std::string* errMsg = nullptr);

/// Minimal JSON string escaper for AdminControlServer responses.
std::string EscapeJsonString(const std::string& input);

} // namespace Unified
