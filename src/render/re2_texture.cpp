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
    bool streaming_flag;
    std::vector<Level> levels;
};

Chain inspect(Bytes file)
{
    (void)resource::read_legacy_render_header("tex", 10, file, file.size());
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
    if (depth != 1 || images != 1 || cube || swizzle != 0xffffffffu || flags > 1 ||
        (format != 98 && format != 99) || width > 4096 || height > 4096)
        throw std::runtime_error("Expected a supported 2D BC7 TEX.10 layout.");

    Chain chain{format, flags == 1, {}};
    std::size_t next = 32 + 16 * count;
    for (unsigned i = 0; i < count; ++i)
    {
        const auto offset = data.read_u64();
        const auto pitch = data.read_u32();
        const auto size = data.read_u32();
        const auto row = ((width + 3) / 4) * 16;
        if (offset != next || pitch != row || size != row * ((height + 3) / 4) ||
            next > file.size() || size > file.size() - next)
            throw std::runtime_error("Invalid BC7 mip extent or pitch.");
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

TextureMip decode(const Level& level)
{
    TextureMip mip{level.width, level.height, {}};
    mip.rgba.resize(static_cast<std::size_t>(level.width) * level.height * 4);
    std::array<std::uint8_t, 64> tile{};
    auto blocks = level.blocks;
    for (std::uint32_t y = 0; y < level.height; y += 4)
    {
        for (std::uint32_t x = 0; x < level.width; x += 4)
        {
            // A BC7 mode is selected by the first set bit of byte zero.
            if (blocks.front() == std::byte{0}) throw std::runtime_error("Missing BC7 mode bit.");
            bcdec_bc7(blocks.data(), tile.data(), 16);
            blocks = blocks.subspan(16);
            const auto bytes = std::min(4u, level.width - x) * 4;
            for (std::uint32_t j = 0; j < std::min(4u, level.height - y); ++j)
                std::copy_n(tile.data() + j * 16, bytes, mip.rgba.data() + ((y + j) * level.width + x) * 4);
        }
    }
    return mip;
}
} // namespace

Re2Texture read_re2_texture(Bytes base, Bytes streaming)
{
    auto chain = inspect(base);
    const bool advertised = chain.streaming_flag;
    if (!streaming.empty())
    {
        auto high = inspect(streaming);
        if (!advertised || high.streaming_flag || high.format != chain.format ||
            high.levels.size() != chain.levels.size() + 1)
            throw std::runtime_error("Incompatible BC7 streaming pair.");
        for (std::size_t i = 0; i < chain.levels.size(); ++i)
        {
            const auto& a = chain.levels[i];
            const auto& b = high.levels[i + 1];
            if (a.width != b.width || a.height != b.height || !std::ranges::equal(a.blocks, b.blocks))
                throw std::runtime_error("Streaming mip differs from base texture.");
        }
        chain = std::move(high);
    }
    Re2Texture result{chain.format, advertised, {}};
    for (const auto& level : chain.levels) result.levels.push_back(decode(level));
    return result;
}
} // namespace reclone::render
