#include "PasswordHash.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace Unified {

namespace {

constexpr size_t kSaltBytes = 16;
constexpr size_t kDkBytes   = 32;
constexpr char   kPrefix[]  = "$pbkdf2-sha256$";

int HexVal(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

bool HexDecode(const char* hex, size_t hexLen, uint8_t* out, size_t expectedBytes) {
    if (!hex || !out || hexLen != expectedBytes * 2) return false;
    for (size_t i = 0; i < expectedBytes; ++i) {
        int hi = HexVal(hex[i * 2]);
        int lo = HexVal(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

std::string HexEncode(const uint8_t* data, size_t len) {
    static const char kHex[] = "0123456789abcdef";
    std::string out(len * 2, '0');
    for (size_t i = 0; i < len; ++i) {
        out[i * 2]     = kHex[(data[i] >> 4) & 0x0F];
        out[i * 2 + 1] = kHex[data[i] & 0x0F];
    }
    return out;
}

bool ConstantTimeBytesEq(const uint8_t* a, size_t aLen, const uint8_t* b, size_t bLen) {
    size_t maxLen = (std::max)(aLen, bLen);
    volatile uint8_t diff = static_cast<uint8_t>(aLen ^ bLen);
    for (size_t i = 0; i < maxLen; ++i) {
        uint8_t ba = (i < aLen) ? a[i] : 0;
        uint8_t bb = (i < bLen) ? b[i] : 0;
        diff |= static_cast<uint8_t>(ba ^ bb);
    }
    return (aLen == bLen) && (diff == 0);
}

bool DerivePbkdf2Sha256(const char* plain,
                        size_t plainLen,
                        const uint8_t* salt,
                        size_t saltLen,
                        unsigned int iterations,
                        uint8_t* outDk,
                        size_t outDkLen) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    NTSTATUS st = BCryptOpenAlgorithmProvider(
        &hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (st < 0 || !hAlg) return false;

    st = BCryptDeriveKeyPBKDF2(
        hAlg,
        reinterpret_cast<PUCHAR>(const_cast<char*>(plain)),
        static_cast<ULONG>(plainLen),
        const_cast<PUCHAR>(salt),
        static_cast<ULONG>(saltLen),
        static_cast<ULONGLONG>(iterations),
        outDk,
        static_cast<ULONG>(outDkLen),
        0);

    BCryptCloseAlgorithmProvider(hAlg, 0);
    return st >= 0;
}

} // namespace

bool HashPassword(const char* plain, std::string& outHash) {
    outHash.clear();
    if (!plain) return false;
    size_t plainLen = std::strlen(plain);
    if (plainLen == 0) return false;

    uint8_t salt[kSaltBytes] = {};
    if (BCryptGenRandom(nullptr, salt, sizeof(salt), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
        return false;
    }

    uint8_t dk[kDkBytes] = {};
    bool ok = DerivePbkdf2Sha256(plain, plainLen, salt, sizeof(salt), kDefaultPbkdf2Iterations, dk, sizeof(dk));
    if (ok) {
        char iterBuf[32] = {};
        _snprintf_s(iterBuf, sizeof(iterBuf), _TRUNCATE, "%u", kDefaultPbkdf2Iterations);
        outHash.reserve(128);
        outHash = kPrefix;
        outHash += iterBuf;
        outHash += '$';
        outHash += HexEncode(salt, sizeof(salt));
        outHash += '$';
        outHash += HexEncode(dk, sizeof(dk));
    }

    SecureZeroMemory(salt, sizeof(salt));
    SecureZeroMemory(dk, sizeof(dk));
    return ok;
}

bool VerifyPassword(const char* plain, const char* stored, bool& outNeedsUpgrade) {
    outNeedsUpgrade = false;
    if (!plain || !stored) return false;
    size_t plainLen = std::strlen(plain);
    size_t storedLen = std::strlen(stored);
    if (plainLen == 0 || storedLen == 0) return false;

    constexpr size_t kPrefixLen = sizeof(kPrefix) - 1;
    if (storedLen < kPrefixLen || std::memcmp(stored, kPrefix, kPrefixLen) != 0) {
        // Legacy plaintext comparison (constant-time)
        bool match = ConstantTimeBytesEq(
            reinterpret_cast<const uint8_t*>(plain), plainLen,
            reinterpret_cast<const uint8_t*>(stored), storedLen);
        if (match) {
            outNeedsUpgrade = true;
        }
        return match;
    }

    // Parse "$pbkdf2-sha256$<iterations>$<32-hex-salt>$<64-hex-dk>"
    const char* pIter = stored + kPrefixLen;
    const char* pDollar1 = std::strchr(pIter, '$');
    if (!pDollar1 || pDollar1 == pIter) return false;

    std::string iterStr(pIter, static_cast<size_t>(pDollar1 - pIter));
    for (char ch : iterStr) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
    }
    unsigned long parsedIter = std::strtoul(iterStr.c_str(), nullptr, 10);
    if (parsedIter < 1000ul || parsedIter > 2000000ul) return false;

    const char* pSalt = pDollar1 + 1;
    const char* pDollar2 = std::strchr(pSalt, '$');
    if (!pDollar2) return false;

    const char* pDk = pDollar2 + 1;
    size_t dkHexLen = std::strlen(pDk);

    uint8_t salt[kSaltBytes] = {};
    uint8_t expectedDk[kDkBytes] = {};
    uint8_t actualDk[kDkBytes] = {};

    bool parsed = HexDecode(pSalt, static_cast<size_t>(pDollar2 - pSalt), salt, sizeof(salt))
        && HexDecode(pDk, dkHexLen, expectedDk, sizeof(expectedDk));

    bool match = false;
    if (parsed && DerivePbkdf2Sha256(plain, plainLen, salt, sizeof(salt),
                                     static_cast<unsigned int>(parsedIter),
                                     actualDk, sizeof(actualDk))) {
        match = ConstantTimeBytesEq(actualDk, sizeof(actualDk), expectedDk, sizeof(expectedDk));
        if (match && parsedIter < kDefaultPbkdf2Iterations) {
            outNeedsUpgrade = true;
        }
    }

    SecureZeroMemory(salt, sizeof(salt));
    SecureZeroMemory(expectedDk, sizeof(expectedDk));
    SecureZeroMemory(actualDk, sizeof(actualDk));
    return match;
}

} // namespace Unified
