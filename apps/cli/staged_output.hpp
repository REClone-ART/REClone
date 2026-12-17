#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>

namespace reclone::cli
{
// Publish only after the closed staging file passes the verifier.
// Requires a trusted local directory with hard link support.
void publish_verified(const std::filesystem::path& destination,
                      std::span<const std::uint8_t> bytes,
                      const std::function<void(const std::filesystem::path&)>& verify);
} // namespace reclone::cli
