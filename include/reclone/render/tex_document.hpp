#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reclone::render
{
// Tight linear TEX.10, TEX.190820018 or TEX.34 layout. All slices of an image/mip are contiguous.
// The record for (image, mip) is levels[image * mips + mip].
struct TexDocument
{
    std::uint32_t version, format, flags;
    std::uint16_t width, height, depth;
    std::uint8_t images, mips;
    bool cube;
    std::vector<std::vector<std::byte>> levels;
};

struct TexPixels
{
    std::uint32_t width, height;
    std::vector<std::uint8_t> rgba8;
    std::vector<float> rgba32f; // HDR only, preserving values outside [0,1].
};

[[nodiscard]] TexDocument read_tex(std::span<const std::byte> file, std::uint32_t version);
[[nodiscard]] std::vector<std::byte> write_tex(const TexDocument& doc);
// Throws unless the larger document supplies one or two extra top mips per
// image and every shared encoded level matches. Does not merge the inputs.
void verify_tex34_pair(const TexDocument& resident, const TexDocument& companion);
[[nodiscard]] TexDocument create_re3_rgba8(std::uint32_t width, std::uint32_t height,
                                          std::span<const std::byte> pixels);
[[nodiscard]] TexPixels decode_tex_slice(const TexDocument& doc, unsigned image = 0,
                                         unsigned mip = 0, unsigned slice = 0);
} // namespace reclone::render
