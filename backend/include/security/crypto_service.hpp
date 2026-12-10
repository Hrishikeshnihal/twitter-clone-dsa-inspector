#pragma once

#include <string>

namespace xclone::security {

/**
 * @brief Maintained cryptographic helpers using:
 *  - phc-winner-argon2 (Argon2id v1.3) for password hashing and verification.
 *  - Windows CNG (BCryptGenRandom) for cryptographically secure session tokens.
 *  - Windows CNG (SHA-256) for hashing session tokens before SQLite storage.
 */
class CryptoService {
public:
    /// Hashes a password with Argon2id and a 16-byte CSPRNG salt. Returns encoded PHC string.
    static bool hash_password_argon2id(const std::string& password, std::string& out_encoded);

    /// Verifies a candidate password against an encoded Argon2id PHC string.
    static bool verify_password_argon2id(const std::string& password, const std::string& encoded);

    /// Generates a 32-byte (256-bit) CSPRNG session token encoded as 64 hex chars.
    static bool generate_session_token(std::string& out_token);

    /// Computes SHA-256 hex digest of a session token for persistent storage.
    static bool sha256_hex(const std::string& input, std::string& out_hex);
};

}  // namespace xclone::security
