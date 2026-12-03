#pragma once

#include <string>

namespace Unified {

constexpr unsigned int kDefaultPbkdf2Iterations = 100000u;

/// Hash a plaintext password using PBKDF2-HMAC-SHA256 via Windows CNG.
/// Format: "$pbkdf2-sha256$<iterations>$<32-hex-salt>$<64-hex-dk>" (<= 117 chars).
bool HashPassword(const char* plain, std::string& outHash);

/// Verify a plaintext password against a stored PBKDF2-SHA256 hash or legacy plaintext.
/// Sets outNeedsUpgrade = true when the stored secret is legacy plaintext or uses fewer
/// iterations than kDefaultPbkdf2Iterations.
bool VerifyPassword(const char* plain, const char* stored, bool& outNeedsUpgrade);

} // namespace Unified
