#include "reclone/render/tex_document.hpp"
#include <cmath>
#include "reclone/render/re2_texture.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/resource/game_profile.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#define BCDECDEF static inline
#define BCDEC_IMPLEMENTATION
#include <bcdec.h>

namespace reclone::render
{
namespace
{
using Bytes = std::span<const std::byte>;

struct Level
{
    std::uint32_t width;
    std::uint32_t height;
    Bytes blocks;
};

struct Chain
{
    std::uint32_t format;
    std::uint32_t texture_type;
    bool streaming_flag;
    std::vector<Level> levels;
};

std::size_t block_size(std::uint32_t format)
{
    switch (format)
    {
    case 71: case 72: case 80: return 8;
    case 83: case 98: case 99: return 16;
    default: throw std::runtime_error("Unsupported legacy texture compression format.");
    }
}

Chain inspect(Bytes file, std::uint32_t version)
{
    if (version != 10 && version != 190820018)
        throw std::runtime_error("Unsupported legacy texture version.");
    (void)resource::read_legacy_render_header("tex", version, file, file.size());
    core::BinaryReader data(file);
    data.seek(8);
    std::uint32_t width = data.read_u16();
    std::uint32_t height = data.read_u16();
    const auto depth = data.read_u16();
    const auto count = data.read_u8();
    const auto images = data.read_u8();
    const auto format = data.read_u32();
    const auto swizzle = data.read_u32();
    const auto cube = data.read_u32();
    const auto flags = data.read_u32();
    // RE3 also carries a five-bit texture type at bits 7-11. It must
    // survive selection of a higher resolution sibling unchanged.
    const auto allowed_flags = version == 10 ? 1u : 0xf81u;
    if (depth != 1 || images != 1 || cube || swizzle != 0xffffffffu || (flags & ~allowed_flags) ||
        width > 4096 || height > 4096)
        throw std::runtime_error("Expected a supported legacy 2D texture layout.");

    if (format == 83) throw std::runtime_error("BC5 requires a TEX.34 document.");
    const bool raw = version == 190820018 && format == 28;
    const auto stride = raw ? 4u : block_size(format);
    Chain chain{format, flags >> 7, (flags & 1u) != 0, {}};
    std::size_t next = 32 + 16 * count;
    for (unsigned i = 0; i < count; ++i)
    {
        const auto offset = data.read_u64();
        const auto pitch = data.read_u32();
        const auto size = data.read_u32();
        const auto row = (raw ? width : (width + 3) / 4) * stride;
        const auto rows = raw ? height : (height + 3) / 4;
        if (offset != next || pitch != row || size != row * rows ||
            next > file.size() || size > file.size() - next)
            throw std::runtime_error("Invalid texture mip extent or pitch.");
        chain.levels.push_back({width, height, file.subspan(next, size)});
        next += size;
        if (width == 1 && height == 1 && i + 1 < count)
            throw std::runtime_error("Unexpected mip after 1x1.");
        width = std::max(1u, width / 2);
        height = std::max(1u, height / 2);
    }
    if (next != file.size()) throw std::runtime_error("Unexpected bytes after the last mip.");
    return chain;
}

TextureMip decode(const Level& level, std::uint32_t format)
{
    TextureMip mip{level.width, level.height, {}};
    mip.rgba.resize(static_cast<std::size_t>(level.width) * level.height * 4);
    if (format == 28)
    {
        std::ranges::copy(level.blocks, std::as_writable_bytes(std::span(mip.rgba)).begin());
        return mip;
    }
    alignas(8) std::array<std::uint8_t, 64> tile{};
    const auto stride = block_size(format);
    // bcdec reads native words. The public input span may be unaligned.
    alignas(8) std::array<std::byte, 16> block{};
    auto blocks = level.blocks;
    for (std::uint32_t y = 0; y < level.height; y += 4)
    {
        for (std::uint32_t x = 0; x < level.width; x += 4)
        {
            std::copy_n(blocks.begin(), stride, block.begin());
            if (format == 80)
            {
                std::array<std::uint8_t, 16> red{};
                bcdec_bc4(block.data(), red.data(), 4);
                for (std::size_t i = 0; i < red.size(); ++i)
                {
                    tile[i * 4] = red[i];
                    tile[i * 4 + 3] = 255;
                }
            }
            else if (format == 83)
            {
                std::array<std::uint8_t, 32> rg{};
                bcdec_bc5(block.data(), rg.data(), 8);
                for (std::size_t i = 0; i < 16; ++i)
                {
                    tile[i * 4] = rg[i * 2];
                    tile[i * 4 + 1] = rg[i * 2 + 1];
                    tile[i * 4 + 3] = 255;
                }
            }
            else if (format == 71 || format == 72)
                bcdec_bc1(block.data(), tile.data(), 16);
            else
            {
                if (block.front() == std::byte{0}) throw std::runtime_error("Missing BC7 mode bit.");
                bcdec_bc7(block.data(), tile.data(), 16);
            }
            blocks = blocks.subspan(stride);
            const auto bytes = std::min(4u, level.width - x) * 4;
            for (std::uint32_t j = 0; j < std::min(4u, level.height - y); ++j)
                std::copy_n(tile.data() + j * 16, bytes, mip.rgba.data() + ((y + j) * level.width + x) * 4);
        }
    }
    return mip;
}
} // namespace

LegacyTexture read_legacy_texture(Bytes base, std::uint32_t version, Bytes streaming, std::size_t max_rgba_bytes)
{
    auto chain = inspect(base, version);
    const bool advertised = chain.streaming_flag;
    if (!streaming.empty())
    {
        auto high = inspect(streaming, version);
        if (!advertised || high.streaming_flag || high.format != chain.format ||
            high.texture_type != chain.texture_type ||
            (high.levels.size() != chain.levels.size() + 1 &&
             high.levels.size() != chain.levels.size() + 2))
            throw std::runtime_error("Incompatible texture streaming pair.");
        const auto extra = high.levels.size() - chain.levels.size();
        for (std::size_t i = 0; i < chain.levels.size(); ++i)
        {
            const auto& a = chain.levels[i];
            const auto& b = high.levels[i + extra];
            if (a.width != b.width || a.height != b.height || !std::ranges::equal(a.blocks, b.blocks))
                throw std::runtime_error("Streaming mip differs from base texture.");
        }
        chain = std::move(high);
    }
    for (const auto& level : chain.levels)
    {
        const auto size = static_cast<std::size_t>(level.width) * level.height * 4;
        if (size > max_rgba_bytes) throw std::runtime_error("Decoded texture budget exceeded.");
        max_rgba_bytes -= size;
    }
    LegacyTexture result{chain.format, advertised, {}};
    for (const auto& level : chain.levels) result.levels.push_back(decode(level, chain.format));
    return result;
}

Re2Texture read_re2_texture(Bytes base, Bytes streaming, std::size_t max_rgba_bytes)
{
    return read_legacy_texture(base, 10, streaming, max_rgba_bytes);
}

TexPixels decode_tex_pixels(std::span<const std::byte> data, unsigned w, unsigned h, unsigned format)
{
    TexPixels out{w,h,{},{}};
    if (format == 49 || format == 61)
    {
        const auto channels = format == 49 ? 2u : 1u;
        out.rgba8.resize(std::size_t{w} * h * 4);
        for (std::size_t i = 0; i < out.rgba8.size(); i += 4)
        {
            out.rgba8[i] = std::to_integer<std::uint8_t>(data[0]);
            if (channels == 2) out.rgba8[i + 1] = std::to_integer<std::uint8_t>(data[1]);
            out.rgba8[i + 3] = 255;
            data = data.subspan(channels);
        }
        return out;
    }
    if (format != 10 && format != 95)
    {
        out.rgba8 = decode({w,h,data}, format == 29 ? 28 : format).rgba;
        return out;
    }
    out.rgba32f.resize(std::size_t{w} * h * 4, 1.0f);
    if (format == 10)
    {
        core::BinaryReader r(data);
        for (float& channel : out.rgba32f)
        {
            const auto bits = r.read_u16();
            const int exponent = (bits >> 10) & 31;
            const int fraction = bits & 1023;
            if (exponent == 31) throw std::runtime_error("Nonfinite HDR channel.");
            const float value = std::ldexp(float(exponent ? fraction + 1024 : fraction),
                                           exponent ? exponent - 25 : -24);
            channel = bits & 32768 ? -value : value;
        }
        return out;
    }
    for (unsigned y = 0; y < h; y += 4)
        for (unsigned x = 0; x < w; x += 4)
        {
            alignas(8) std::array<std::byte, 16> block;
            std::copy_n(data.begin(), 16, block.begin());
            std::array<float, 48> rgb{};
            bcdec_bc6h_float(block.data(), rgb.data(), 12, 0);
            data = data.subspan(16);
            for (unsigned j = 0; j < 4 && y + j < h; ++j)
                for (unsigned i = 0; i < 4 && x + i < w; ++i)
                    std::copy_n(rgb.data() + (j*4+i)*3, 3, out.rgba32f.data() + ((y+j)*w+x+i)*4);
        }
    return out;
}
} // namespace reclone::render
