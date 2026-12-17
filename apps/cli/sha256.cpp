#include "sha256.hpp"

#include <array>
#include <limits>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#endif

namespace reclone::cli
{
std::string sha256(std::span<const std::uint8_t> bytes)
{
    std::array<unsigned char, 32> digest{};
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (bytes.size() > (std::numeric_limits<ULONG>::max)() ||
        BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
    {
        throw std::runtime_error("Unable to initialize SHA-256.");
    }
    // CNG declares the input buffer as PUCHAR even though it is read-only.
    const auto status = BCryptHash(
        algorithm, nullptr, 0, const_cast<PUCHAR>(bytes.data()),
        static_cast<ULONG>(bytes.size()), digest.data(), static_cast<ULONG>(digest.size())
    );
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status < 0)
#else
    if (EVP_Digest(bytes.data(), bytes.size(), digest.data(), nullptr, EVP_sha256(), nullptr) != 1)
#endif
    {
        throw std::runtime_error("SHA-256 calculation failed.");
    }

    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    result.reserve(digest.size() * 2);
    for (const auto byte : digest)
    {
        result.push_back(hex[byte >> 4]);
        result.push_back(hex[byte & 15]);
    }
    return result;
}
} // namespace reclone::cli
