#include "security/crypto_service.hpp"

#include <argon2.h>
#include <windows.h>
#include <bcrypt.h>

#include <array>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <vector>

namespace xclone::security {

namespace {

std::string to_hex(const uint8_t* data, size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < len; ++i) {
        oss << std::setw(2) << static_cast<unsigned int>(data[i]);
    }
    return oss.str();
}

bool random_bytes(uint8_t* out, size_t len) {
    const NTSTATUS status = BCryptGenRandom(
        nullptr,
        out,
        static_cast<ULONG>(len),
        BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    return status >= 0;
}

}  // namespace

bool CryptoService::hash_password_argon2id(const std::string& password, std::string& out_encoded) {
    std::array<uint8_t, 16> salt{};
    if (!random_bytes(salt.data(), salt.size())) {
        return false;
    }

    // Exhibition-tuned Argon2id parameters (t=2, m=16 MiB, p=1) for responsive local auth.
    constexpr uint32_t t_cost = 2;
    constexpr uint32_t m_cost = 16384;
    constexpr uint32_t parallelism = 1;
    constexpr uint32_t hash_len = 32;

    std::array<char, 128> encoded{};
    const int rc = argon2id_hash_encoded(
        t_cost,
        m_cost,
        parallelism,
        password.data(),
        password.size(),
        salt.data(),
        salt.size(),
        hash_len,
        encoded.data(),
        encoded.size());

    if (rc != ARGON2_OK) {
        return false;
    }
    out_encoded = std::string(encoded.data());
    return true;
}

bool CryptoService::verify_password_argon2id(const std::string& password,
                                             const std::string& encoded) {
    if (encoded.empty()) return false;
    const int rc = argon2id_verify(encoded.c_str(), password.data(), password.size());
    return rc == ARGON2_OK;
}

bool CryptoService::generate_session_token(std::string& out_token) {
    std::array<uint8_t, 32> bytes{};
    if (!random_bytes(bytes.data(), bytes.size())) {
        return false;
    }
    out_token = to_hex(bytes.data(), bytes.size());
    return true;
}

bool CryptoService::sha256_hex(const std::string& input, std::string& out_hex) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;

    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) {
        return false;
    }

    DWORD obj_len = 0;
    DWORD data_len = 0;
    if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&obj_len),
                          sizeof(DWORD), &data_len, 0) < 0) {
        BCryptCloseAlgorithmProvider(alg, 0);
        return false;
    }

    std::vector<uint8_t> hash_obj(obj_len);
    std::array<uint8_t, 32> digest{};
    bool ok = false;

    if (BCryptCreateHash(alg, &hash, hash_obj.data(), obj_len, nullptr, 0, 0) >= 0) {
        if (BCryptHashData(hash,
                           reinterpret_cast<PUCHAR>(const_cast<char*>(input.data())),
                           static_cast<ULONG>(input.size()),
                           0) >= 0) {
            if (BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) >= 0) {
                out_hex = to_hex(digest.data(), digest.size());
                ok = true;
            }
        }
        BCryptDestroyHash(hash);
    }

    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

}  // namespace xclone::security
