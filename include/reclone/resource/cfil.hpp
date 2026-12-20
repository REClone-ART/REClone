#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>
#include <vector>

namespace reclone::resource
{
using CfilGuid = std::array<std::byte, 16>; // On-disk GUID order, as in UUID.bytes_le.

struct CfilIndices
{
    std::uint8_t layer{};
    std::vector<std::uint8_t> masks;
    std::array<std::byte, 2> reserved{};
    std::vector<std::byte> alignment;
    std::array<std::byte, 16> trailer{};
};

struct CfilGuids
{
    CfilGuid layer{};
    std::vector<CfilGuid> masks;
    // REasy assigns semantics to these bytes. Preserve them even in the
    // common case where the other reader treats them as padding.
    std::uint32_t status_raw{};
    CfilGuid material_raw{};
    std::vector<CfilGuid> attributes;
};

using Cfil = std::variant<CfilIndices, CfilGuids>;
[[nodiscard]] Cfil read_cfil(std::span<const std::byte> bytes, unsigned version);
[[nodiscard]] std::vector<std::byte> write_cfil(const Cfil& document);
} // namespace reclone::resource
