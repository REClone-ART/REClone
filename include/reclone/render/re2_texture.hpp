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

struct Re2Texture
{
    std::uint32_t dxgi_format; // 98 linear or 99 sRGB. RGBA bytes retain the source encoding.
    bool has_streaming_sibling;
    std::vector<TextureMip> levels;
};

// Decode a single 2D TEX.10, or verify and select its complete higher-resolution
// sibling. A supplied sibling must contain the entire base chain unchanged.
[[nodiscard]] Re2Texture read_re2_texture(std::span<const std::byte> base,
                                          std::span<const std::byte> streaming = {});
} // namespace reclone::render
