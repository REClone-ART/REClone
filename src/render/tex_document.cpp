#include "reclone/render/tex_document.hpp"
#include "reclone/core/binary_writer.hpp"
#include "reclone/resource/game_profile.hpp"

#include <algorithm>
#include <stdexcept>

namespace reclone::render
{
namespace
{
constexpr std::size_t limit = 128u << 20;
void require(bool ok)
{
    if (!ok) throw std::runtime_error("Invalid or unsupported TEX layout.");
}

struct Layout
{
    std::uint32_t width, height, depth, pitch, slice_size;
    std::size_t offset, size;
};

std::vector<Layout> layout(const TexDocument& d)
{
    const bool rt = d.version == 34;
    require((rt || d.version == 10 || d.version == 190820018) && d.width && d.width <= 4096 &&
            d.height && d.height <= 4096 && d.depth && d.depth <= 256 && d.images && d.mips &&
            d.mips <= 13 && !(d.flags & ~(d.version == 10 ? 1u : 0xf81u)));
    require(!d.cube || (d.images == 6 && d.depth == 1 && d.width == d.height));
    require(d.depth == 1 || d.images == 1);
    if (rt)
    {
        // Restrict cube and volume layouts to the verified RT formats.
        if (d.cube) require(d.format == 10 || d.format == 95);
        if (d.depth > 1)
            require(d.format == 10 || d.format == 29 || d.format == 72 || d.format == 80);
    }
    if (d.version == 10) require(d.images == 1 && d.depth == 1);
    unsigned unit = 0, edge = 4;
    switch (d.format)
    {
    case 71: case 72: case 80: unit = 8; break;
    case 83: require(rt); unit = 16; break;
    case 98: case 99: unit = 16; break;
    case 95: require(rt || d.version == 190820018); unit = 16; break;
    case 49: case 61:
        require(rt);
        unit = d.format == 49 ? 2 : 1;
        edge = 1;
        break;
    case 10: case 28: case 29:
        require(rt || d.version == 190820018);
        unit = d.format == 10 ? 8 : 4;
        edge = 1;
        break;
    default: throw std::runtime_error("Unsupported TEX format.");
    }
    std::size_t offset = (rt ? 40 : 32) + 16 * d.images * d.mips;
    std::vector<Layout> result;
    for (unsigned i = 0; i < d.images; ++i)
    {
        unsigned w = d.width, h = d.height, z = d.depth;
        for (unsigned m = 0; m < d.mips; ++m)
        {
            const auto pitch = ((w + edge - 1) / edge) * unit;
            const auto slice = pitch * ((h + edge - 1) / edge);
            require(slice <= (limit - offset) / z);
            const auto size = std::size_t{slice} * z;
            result.push_back({w, h, z, pitch, slice, offset, size});
            offset += size;
            require(m + 1 == d.mips || w > 1 || h > 1 || z > 1);
            w = std::max(1u, w / 2);
            h = std::max(1u, h / 2);
            z = std::max(1u, z / 2);
        }
    }
    return result;
}

void validate_blocks(std::span<const std::byte> data, unsigned format)
{
    if (format != 95 && format != 98 && format != 99) return;
    for (std::size_t i = 0; i < data.size(); i += 16)
    {
        const auto mode = std::to_integer<unsigned>(data[i]);
        if (format == 95) require((mode & 0x13) != 0x13); // Four reserved BC6H modes
        else require(mode != 0);
    }
}
} // namespace

TexDocument read_tex(std::span<const std::byte> file, std::uint32_t version)
{
    require(file.size() <= limit);
    (void)resource::read_legacy_render_header("tex", version, file, file.size());
    core::BinaryReader r(file);
    r.seek(8);
    TexDocument doc{};
    doc.version = version;
    doc.width = r.read_u16();
    doc.height = r.read_u16();
    doc.depth = r.read_u16();
    if (version == 34)
    {
        doc.images = r.read_u8();
        doc.mips = r.read_u8() / 16; // Header reader already checked divisibility.
    }
    else
    {
        doc.mips = r.read_u8();
        doc.images = r.read_u8();
    }
    doc.format = r.read_u32();
    require(r.read_u32() == 0xffffffffu);
    const auto marker = r.read_u32();
    require(marker == 0 || marker == 4);
    doc.cube = marker == 4;
    doc.flags = r.read_u32();
    if (version == 34) require(r.read_u64() == 0);
    const auto rows = layout(doc);
    require(rows.back().offset + rows.back().size == file.size());
    for (const auto& row : rows)
    {
        require(r.read_u64() == row.offset && r.read_u32() == row.pitch && r.read_u32() == row.slice_size);
        const auto bytes = file.subspan(row.offset, row.size);
        validate_blocks(bytes, doc.format);
        doc.levels.emplace_back(bytes.begin(), bytes.end());
    }
    return doc;
}

std::vector<std::byte> write_tex(const TexDocument& doc)
{
    const auto rows = layout(doc);
    require(doc.levels.size() == rows.size());
    std::vector<std::byte> bytes(rows.back().offset + rows.back().size);
    core::BinaryWriter w(bytes);
    w.write_u32(0x00584554);
    w.write_u32(doc.version);
    w.write_u16(doc.width);
    w.write_u16(doc.height);
    w.write_u16(doc.depth);
    if (doc.version == 34)
    {
        w.write_u8(doc.images);
        w.write_u8(static_cast<std::uint8_t>(doc.mips * 16));
    }
    else
    {
        w.write_u8(doc.mips);
        w.write_u8(doc.images);
    }
    w.write_u32(doc.format);
    w.write_u32(0xffffffffu);
    w.write_u32(doc.cube ? 4 : 0);
    w.write_u32(doc.flags);
    if (doc.version == 34) w.write_u64(0);
    for (const auto& row : rows)
    {
        w.write_u64(row.offset);
        w.write_u32(row.pitch);
        w.write_u32(row.slice_size);
    }
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        require(doc.levels[i].size() == rows[i].size);
        validate_blocks(doc.levels[i], doc.format);
        w.write_bytes(doc.levels[i]);
    }
    return bytes;
}

void verify_tex34_pair(const TexDocument& low, const TexDocument& high)
{
    require(low.version == 34 && high.version == 34 && low.images == high.images &&
            !low.cube && !high.cube && low.depth == 1 && high.depth == 1 &&
            low.format == high.format && (low.flags & 1u) && high.flags == (low.flags & ~1u) &&
            (high.mips == low.mips + 1 || high.mips == low.mips + 2));
    const unsigned extra = high.mips - low.mips;
    const auto a = layout(low);
    const auto b = layout(high);
    require(low.levels.size() == a.size() && high.levels.size() == b.size());
    for (unsigned image = 0; image < low.images; ++image)
    {
        const auto first = image * high.mips;
        for (unsigned mip = 0; mip < extra; ++mip)
        {
            require(high.levels[first + mip].size() == b[first + mip].size);
            validate_blocks(high.levels[first + mip], high.format);
        }
        for (unsigned mip = 0; mip < low.mips; ++mip)
        {
            const auto i = image * low.mips + mip;
            const auto j = first + extra + mip;
            require(a[i].width == b[j].width && a[i].height == b[j].height &&
                    low.levels[i].size() == a[i].size && low.levels[i] == high.levels[j]);
            validate_blocks(low.levels[i], low.format);
        }
    }
}

TexDocument create_re3_rgba8(unsigned width, unsigned height, std::span<const std::byte> pixels)
{
    require(width && height && width <= 4096 && height <= 4096 && pixels.size() == width * height * 4);
    TexDocument doc{190820018, 28, 0, static_cast<std::uint16_t>(width),
                    static_cast<std::uint16_t>(height), 1, 1, 1, false, {}};
    doc.levels.emplace_back(pixels.begin(), pixels.end());
    return doc;
}

// The original 2D reader owns the single compiled copy of bcdec.
TexPixels decode_tex_pixels(std::span<const std::byte>, unsigned, unsigned, unsigned);

TexPixels decode_tex_slice(const TexDocument& doc, unsigned image, unsigned mip, unsigned slice)
{
    const auto rows = layout(doc);
    require(image < doc.images && mip < doc.mips && rows.size() == doc.levels.size());
    const auto index = image * doc.mips + mip;
    const auto& row = rows[index];
    require(slice < row.depth && doc.levels[index].size() == row.size);
    auto bytes = std::span(doc.levels[index]).subspan(std::size_t{slice} * row.slice_size, row.slice_size);
    validate_blocks(bytes, doc.format);
    return decode_tex_pixels(bytes, row.width, row.height, doc.format);
}
} // namespace reclone::render
