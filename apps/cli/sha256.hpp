#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace reclone::cli
{
[[nodiscard]] std::string sha256(std::span<const std::uint8_t> bytes);
}
