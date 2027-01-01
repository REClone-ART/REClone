#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reclone::render
{
struct TextureMip
{
    std::uint32_t width;
    std::uint32_t height;
    std::vector<std::uint8_t> rgba;
};

struct LegacyTexture
{
    std::uint32_t dxgi_format; // RGBA8 (28), BC1 (71/72), BC4 (80) or BC7 (98/99).
    [[nodiscard]] bool srgb() const noexcept { return dxgi_format == 72 || dxgi_format == 99; }
    bool has_streaming_sibling;
    std::vector<TextureMip> levels;
};
using Re2Texture = LegacyTexture;

// The on-disk version must match the selected layout. A companion must
// prepend one or two higher-resolution mips and retain the complete base chain.
[[nodiscard]] LegacyTexture read_legacy_texture(std::span<const std::byte> base, std::uint32_t version,
                                                std::span<const std::byte> streaming = {},
                                                std::size_t max_rgba_bytes = 128u << 20);

// Decode a single 2D TEX.10, or verify and select its complete higher-resolution
// sibling. A supplied sibling must contain the entire base chain unchanged.
[[nodiscard]] Re2Texture read_re2_texture(std::span<const std::byte> base,
                                          std::span<const std::byte> streaming = {},
                                          std::size_t max_rgba_bytes = 128u << 20);
} // namespace reclone::render
