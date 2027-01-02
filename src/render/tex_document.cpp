#include "reclone/render/tex_document.hpp"
#include "reclone/core/binary_writer.hpp"
#include "reclone/resource/game_profile.hpp"
#include "reclone/resource/tex_profile.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>

namespace reclone::render
{
namespace
{
constexpr std::size_t limit = 128u << 20;
void require(bool ok)
{
    if (!ok) throw std::runtime_error("Invalid or unsupported TEX layout.");
}

TexStorage resolve_storage(const resource::TexProfile& profile, TexStorage requested)
{
    if (profile.layout == resource::TexLayout::Shared)
    {
        if (requested == TexStorage::Inline || requested == TexStorage::Stored) return requested;
        throw std::runtime_error("TEX.251111100 requires explicit inline or stored layout.");
    }
    const auto fixed = profile.layout == resource::TexLayout::Stored ? TexStorage::Stored : TexStorage::Inline;
    require(requested == TexStorage::Automatic || requested == fixed);
    return fixed;
}

struct Layout
{
    std::uint32_t width, height, depth, tight_pitch, pitch, slice_size;
    std::size_t offset, size; // Virtual offset excludes the optional stored directory.

    std::size_t tight_size() const { return (size / pitch) * tight_pitch; }
};

enum class LayoutUse { Document, Create, Pair };

// Bind input pitches to a checked layout. For writes, derive the pitches from
// preserved padding. Newly created levels use the profile's default alignment.
std::vector<Layout> layout(const TexDocument& d, core::BinaryReader* directory = nullptr,
                           LayoutUse use = LayoutUse::Document)
{
    const auto& profile = resource::tex_profile(d.version);
    const bool stored = resolve_storage(profile, d.storage) == TexStorage::Stored;
    const bool rt = d.version == 34;
    const bool re3 = d.version == 190820018;
    const bool modern = profile.layout != resource::TexLayout::Legacy;
    const unsigned flags = rt || re3 ? 0xf81u : (d.version == 10 || d.version == 11 ? 1u : 0u);
    require(d.width && d.width <= 4096 && d.height && d.height <= 4096 &&
            d.depth && d.depth <= 256 && d.images && d.mips && d.mips <= 13 && !(d.flags & ~flags));
    require(!d.cube || (d.images == 6 && d.depth == 1 && d.width == d.height));
    require(d.depth == 1 || d.images == 1);
    if (use == LayoutUse::Pair)
    {
        // Keep TEX.10 arrays outside the editable document and 2D material paths.
        const bool single = (re3 || rt) && d.images == 1 &&
                            (d.format == 71 || d.format == 98 || d.format == 99);
        const bool bc4 = d.format == 80 && d.images == 9;
        const bool bc7 = !rt && d.format == 98 && (d.images == 32 || d.images == 64);
        if ((!single && !bc4 && !bc7) || d.cube || d.depth != 1)
            throw std::runtime_error("Unsupported TEX pair format or image count.");
    }
    else if (!rt && !re3) require(d.images == 1 && d.depth == 1);
    if (rt)
    {
        if (d.cube) require(d.format == 10 || d.format == 95);
        if (d.depth > 1)
            require(d.format == 10 || d.format == 29 || d.format == 72 || d.format == 80);
    }
    unsigned unit = 0, edge = 4;
    switch (d.format)
    {
    case 71: case 72: case 80: unit = 8; break;
    case 83: require(modern); unit = 16; break;
    case 98: case 99: unit = 16; break;
    case 95: require(rt || re3); unit = 16; break;
    case 49: case 61:
        require(modern);
        unit = d.format == 49 ? 2 : 1;
        edge = 1;
        break;
    case 10: require(rt || re3); unit = 8; edge = 1; break;
    case 28: case 29: require(modern || re3); unit = 4; edge = 1; break;
    default: throw std::runtime_error("Unsupported TEX format.");
    }

    const auto count = std::size_t{d.images} * d.mips;
    require(d.row_padding.empty() || (profile.aligned_rows && d.row_padding.size() == count));
    const auto budget = limit - (stored ? 8 * count : 0);
    std::size_t offset = profile.header_size() + 16 * count;
    std::vector<Layout> result;
    result.reserve(count);
    for (unsigned i = 0; i < d.images; ++i)
    {
        unsigned w = d.width, h = d.height, z = d.depth;
        for (unsigned m = 0; m < d.mips; ++m)
        {
            const auto tight = ((w + edge - 1) / edge) * unit;
            const auto aligned = profile.aligned_rows ? ((tight + 255u) & ~255u) : tight;
            const auto padding = d.row_padding.empty() ? 0 : d.row_padding[result.size()].size();
            auto pitch = use == LayoutUse::Create || padding ? aligned : tight;
            if (directory)
            {
                require(directory->read_u64() == offset);
                pitch = directory->read_u32();
                require(pitch == tight || pitch == aligned);
            }
            const auto slice = pitch * ((h + edge - 1) / edge);
            if (directory) require(directory->read_u32() == slice);
            require(slice <= (budget - offset) / z);
            const auto size = std::size_t{slice} * z;
            const Layout row{w, h, z, tight, pitch, slice, offset, size};
            if (!directory && use != LayoutUse::Create) require(padding == row.size - row.tight_size());
            result.push_back(row);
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
// The marker belongs to the physical chunk, so a one-byte R8 row can
// contribute its first padding byte. Reject even same-size compressed input.
void check_stored_prefix(std::span<const std::byte> bytes)
{
    if (bytes.size() >= 2 && bytes[0] == std::byte{0x04} && bytes[1] == std::byte{0xfb})
        throw std::runtime_error("Compressed or ambiguous stored TEX mip.");
}

void validate_edit(const TexDocument& doc, const Layout& row, std::size_t index,
                   std::span<const std::byte> payload)
{
    require(payload.size() == row.tight_size());
    validate_blocks(payload, doc.format);
    if (doc.format == 10)
    {
        // Keep the same finite binary16 domain as the pixel decoder. An
        // untouched document can still preserve arbitrary source bits.
        for (std::size_t i = 1; i < payload.size(); i += 2)
            if ((std::to_integer<unsigned>(payload[i]) & 0x7cu) == 0x7cu)
                throw std::runtime_error("Nonfinite HDR channel.");
    }
    if (resolve_storage(resource::tex_profile(doc.version), doc.storage) == TexStorage::Stored)
    {
        if (row.tight_pitch == 1 && row.pitch > 1)
        {
            const std::byte prefix[]{payload.front(), doc.row_padding.at(index).front()};
            check_stored_prefix(prefix);
        }
        else check_stored_prefix(payload);
    }
}

void read_level(TexDocument& doc, const Layout& row, std::span<const std::byte> bytes)
{
    if (row.tight_pitch == row.pitch)
    {
        doc.levels.emplace_back(bytes.begin(), bytes.end());
        return;
    }
    if (doc.row_padding.empty()) doc.row_padding.resize(std::size_t{doc.images} * doc.mips);
    auto& padding = doc.row_padding[doc.levels.size()];
    auto& level = doc.levels.emplace_back();
    padding.reserve(row.size - row.tight_size());
    level.reserve(row.tight_size());
    while (!bytes.empty())
    {
        const auto line = bytes.first(row.pitch);
        level.insert(level.end(), line.begin(), line.begin() + row.tight_pitch);
        padding.insert(padding.end(), line.begin() + row.tight_pitch, line.end());
        bytes = bytes.subspan(row.pitch);
    }
}

void write_level(core::BinaryWriter& w, const Layout& row, const TexDocument& doc, std::size_t i)
{
    auto data = std::span(doc.levels[i]);
    if (row.tight_pitch == row.pitch)
    {
        w.write_bytes(data);
        return;
    }
    auto padding = std::span(doc.row_padding[i]);
    const auto gap = row.pitch - row.tight_pitch;
    while (!data.empty())
    {
        w.write_bytes(data.first(row.tight_pitch));
        w.write_bytes(padding.first(gap));
        data = data.subspan(row.tight_pitch);
        padding = padding.subspan(gap);
    }
}

struct Directory
{
    TexDocument header;
    std::vector<Layout> rows;
    std::size_t extra;
};

Directory read_directory(std::span<const std::byte> file, std::uint32_t version, TexStorage storage,
                         LayoutUse use)
{
    require(file.size() <= limit);
    (void)resource::read_legacy_render_header("tex", version, file, file.size());
    const auto& profile = resource::tex_profile(version);
    core::BinaryReader r(file);
    r.seek(8);
    TexDocument doc{};
    doc.version = version;
    doc.storage = resolve_storage(profile, storage);
    doc.width = r.read_u16();
    doc.height = r.read_u16();
    doc.depth = r.read_u16();
    if (profile.layout != resource::TexLayout::Legacy)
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
    if (profile.layout != resource::TexLayout::Legacy) require(r.read_u64() == 0);
    auto rows = layout(doc, &r, use);
    const bool stored = doc.storage == TexStorage::Stored;
    const auto extra = stored ? 8 * rows.size() : 0;
    require(rows.back().offset + rows.back().size + extra == file.size());
    if (stored)
    {
        // Only contiguous raw records. Offsets in this second table are
        // relative to the physical payload following both directories.
        for (const auto& row : rows)
        {
            require(r.read_u32() == row.size && r.read_u32() == row.offset - rows.front().offset);
            check_stored_prefix(file.subspan(row.offset + extra, row.size));
        }
    }
    return {std::move(doc), std::move(rows), extra};
}
} // namespace

TexDocument read_tex(std::span<const std::byte> file, std::uint32_t version, TexStorage storage)
{
    auto directory = read_directory(file, version, storage, LayoutUse::Document);
    auto& doc = directory.header;
    for (const auto& row : directory.rows)
    {
        read_level(doc, row, file.subspan(row.offset + directory.extra, row.size));
        validate_blocks(doc.levels.back(), doc.format);
    }
    return std::move(doc);
}

std::vector<std::byte> write_tex(const TexDocument& doc)
{
    const auto rows = layout(doc);
    require(doc.levels.size() == rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        require(doc.levels[i].size() == rows[i].tight_size());
        validate_blocks(doc.levels[i], doc.format);
    }
    const auto& profile = resource::tex_profile(doc.version);
    const bool stored = resolve_storage(profile, doc.storage) == TexStorage::Stored;
    const auto extra = stored ? 8 * rows.size() : 0;
    std::vector<std::byte> bytes(rows.back().offset + rows.back().size + extra);
    core::BinaryWriter w(bytes);
    w.write_u32(0x00584554);
    w.write_u32(doc.version);
    w.write_u16(doc.width);
    w.write_u16(doc.height);
    w.write_u16(doc.depth);
    if (profile.layout != resource::TexLayout::Legacy)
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
    if (profile.layout != resource::TexLayout::Legacy) w.write_u64(0);
    for (const auto& row : rows)
    {
        w.write_u64(row.offset);
        w.write_u32(row.pitch);
        w.write_u32(row.slice_size);
    }
    if (stored)
    {
        for (const auto& row : rows)
        {
            w.write_u32(static_cast<std::uint32_t>(row.size));
            w.write_u32(static_cast<std::uint32_t>(row.offset - rows.front().offset));
        }
    }
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        write_level(w, rows[i], doc, i);
        if (stored) check_stored_prefix(std::span(bytes).subspan(rows[i].offset + extra, rows[i].size));
    }
    require(w.eof());
    return bytes;
}

LegacyTexArrayPair inspect_legacy_tex_array_pair(std::span<const std::byte> resident,
                                                std::span<const std::byte> companion,
                                                std::uint32_t version)
{
    if (version != 10 && version != 190820018)
        throw std::runtime_error("Expected a TEX.10 or TEX.190820018 array pair.");
    return inspect_tex_array_pair(resident, companion, version);
}

TexArrayPair inspect_tex_array_pair(std::span<const std::byte> resident,
                                    std::span<const std::byte> companion,
                                    std::uint32_t version)
{
    auto pair = inspect_tex_pair_layout(resident, companion, version);
    if (pair.images == 1) throw std::runtime_error("Expected a texture array pair.");
    return pair;
}

TexPairLayout inspect_tex_pair_layout(std::span<const std::byte> resident,
                                      std::span<const std::byte> companion,
                                      std::uint32_t version)
{
    if (version != 10 && version != 190820018 && version != 34)
        throw std::runtime_error("Unsupported TEX pair version.");
    const auto a = read_directory(resident, version, TexStorage::Inline, LayoutUse::Pair);
    const auto b = read_directory(companion, version, TexStorage::Inline, LayoutUse::Pair);
    const auto& low = a.header;
    const auto& high = b.header;
    // Both counts come from the directories. The streaming flag does not encode the gap.
    const unsigned leading = (low.images == 1 || low.format == 80) ? 3u : 2u;
    if (low.format != high.format || low.images != high.images || high.mips != low.mips + leading ||
        !(low.flags & 1u) || high.flags != (low.flags & ~1u))
        throw std::runtime_error("Incompatible texture pair.");

    TexPairLayout result{version, low.format, low.images, low.width, low.height, low.mips, low.flags,
                         high.width, high.height, high.mips, high.flags, {}};
    result.levels.reserve(a.rows.size());
    for (unsigned image = 0; image < low.images; ++image)
    {
        // Each image has its own leading levels, so the two table strides differ.
        for (unsigned mip = 0; mip < high.mips; ++mip)
        {
            const auto& y = b.rows[image * high.mips + mip];
            const auto blocks = companion.subspan(y.offset, y.size);
            validate_blocks(blocks, high.format);
            if (mip < leading) continue;
            const auto resident_mip = mip - leading;
            const auto& x = a.rows[image * low.mips + resident_mip];
            if (x.width != y.width || x.height != y.height ||
                !std::ranges::equal(resident.subspan(x.offset, x.size), blocks))
                throw std::runtime_error("Streaming mip differs from resident texture.");
            result.levels.push_back({image, resident_mip, mip, x.width, x.height, x.pitch,
                                     x.offset, y.offset, x.size});
        }
    }
    return result;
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

TexDocument create_tex_level(std::uint32_t version, std::uint32_t width, std::uint32_t height,
                             std::uint32_t format, std::span<const std::byte> payload, TexStorage storage)
{
    require(width && height && width <= 4096 && height <= 4096);
    TexDocument doc{version, format, 0, static_cast<std::uint16_t>(width),
                    static_cast<std::uint16_t>(height), 1, 1, 1, false, {}};
    doc.storage = resolve_storage(resource::tex_profile(version), storage);
    const auto row = layout(doc, nullptr, LayoutUse::Create).front();
    require(payload.size() == row.tight_size());
    if (row.pitch != row.tight_pitch) doc.row_padding.emplace_back(row.size - row.tight_size());
    validate_edit(doc, row, 0, payload);
    doc.levels.emplace_back(payload.begin(), payload.end());
    return doc;
}

void replace_tex_level(TexDocument& doc, std::size_t index, std::span<const std::byte> payload)
{
    const auto rows = layout(doc);
    require(doc.levels.size() == rows.size() && index < rows.size());
    const auto& row = rows[index];
    require(doc.levels[index].size() == row.tight_size());
    validate_edit(doc, row, index, payload);
    // Construct separately so callers can pass an existing level of the document.
    doc.levels[index] = std::vector<std::byte>(payload.begin(), payload.end());
}

TexDocument create_re3_rgba8(unsigned width, unsigned height, std::span<const std::byte> pixels)
{
    return create_tex_level(190820018, width, height, 28, pixels);
}

// The original 2D reader owns the single compiled copy of bcdec.
TexPixels decode_tex_pixels(std::span<const std::byte>, unsigned, unsigned, unsigned);

TexPixels decode_tex_slice(const TexDocument& doc, unsigned image, unsigned mip, unsigned slice)
{
    const auto rows = layout(doc);
    require(image < doc.images && mip < doc.mips && rows.size() == doc.levels.size());
    const auto index = image * doc.mips + mip;
    const auto& row = rows[index];
    require(slice < row.depth && doc.levels[index].size() == row.tight_size());
    const auto slice_bytes = row.tight_size() / row.depth;
    auto bytes = std::span(doc.levels[index]).subspan(slice * slice_bytes, slice_bytes);
    validate_blocks(bytes, doc.format);
    return decode_tex_pixels(bytes, row.width, row.height, doc.format);
}

namespace
{
// Both RE3 enums start with Default. Only the legacy on-disk index skips it.
// The sentinel is 19 in legacy and 20 in RT. Leave unrecognized indices raw.
void describe_type(Re3TexComparison& result, Re3TexProfile profile)
{
    static constexpr std::string_view names[] = {
        "Default", "Base", "BaseAlpha", "Normal", "Roughness", "Metallic", "Mask1ch", "Mask2ch",
        "Mask3ch", "Mask4ch", "BaseDielectric", "BaseMetallic", "NormalRoughness",
        "Normal2chRoughness", "HDR", "Light", "Image", "ImageAlpha", "AlphaGamma", "BlackWhite"};
    const bool legacy = profile == Re3TexProfile::Legacy;
    result.stored_type = (result.resident.flags >> 7) & 31u;
    const auto value = result.stored_type + (legacy ? 1u : 0u);
    if (value >= (legacy ? 19u : std::size(names))) return;
    result.type_value = value;
    result.type_name = names[value];
}

std::span<const Layout> image_rows(const Directory& dir, unsigned image)
{
    const auto mips = dir.header.mips;
    return std::span(dir.rows).subspan(image * mips, mips);
}

Re3TexComparison::Chain describe_chain(const TexDocument& header, std::span<const Layout> rows,
                                      std::span<const std::byte> file)
{
    Re3TexComparison::Chain chain{header.flags, {}};
    chain.levels.reserve(rows.size());
    for (const auto& row : rows)
    {
        validate_blocks(file.subspan(row.offset, row.size), header.format);
        chain.levels.push_back({row.width, row.height, row.pitch, row.offset, row.size});
    }
    return chain;
}

TexDifferences compare_mip(std::span<const std::byte> a, std::span<const std::byte> b,
                           const Re3TexComparison::Chain::Level& row, unsigned format)
{
    TexDifferences result;
    const unsigned stride = format == 71 ? 8u : 16u;
    result.blocks = static_cast<std::uint32_t>(row.size / stride);
    result.pixels = row.width * row.height;
    for (std::size_t i = 0; i < row.size; i += stride)
        if (!std::ranges::equal(a.subspan(i, stride), b.subspan(i, stride))) ++result.changed_blocks;
    if (!result.changed_blocks) return result;

    // Different encodings can decode identically. The decoder clips edge blocks
    // to the logical image and returns raw RGBA8 even for sRGB resources.
    const auto left = decode_tex_pixels(a, row.width, row.height, format);
    const auto right = decode_tex_pixels(b, row.width, row.height, format);
    for (std::size_t i = 0; i < left.rgba8.size(); i += 4)
    {
        bool changed = false;
        for (unsigned c = 0; c < 4; ++c)
        {
            const auto delta = static_cast<std::uint32_t>(std::abs(left.rgba8[i + c] - right.rgba8[i + c]));
            if (!delta) continue;
            changed = true;
            ++result.changed_channels[c];
            result.max_delta[c] = std::max(result.max_delta[c], delta);
        }
        if (changed) ++result.changed_pixels;
    }
    return result;
}

// One image has at most 13 levels of at most 4096 x 4096 pixels. Across a BC7
// array, each 16-byte block covers at most 16 logical pixels. The resident file
// limit therefore bounds every block, pixel and individual component sum.
static_assert(limit <= std::numeric_limits<std::uint32_t>::max());
void accumulate(TexDifferences& total, const TexDifferences& level)
{
    total.blocks += level.blocks;
    total.changed_blocks += level.changed_blocks;
    total.pixels += level.pixels;
    total.changed_pixels += level.changed_pixels;
    for (unsigned c = 0; c < 4; ++c)
    {
        total.changed_channels[c] += level.changed_channels[c];
        total.max_delta[c] = std::max(total.max_delta[c], level.max_delta[c]);
    }
}

Re3TexComparison describe_image(const Directory& a, std::span<const std::byte> resident,
                                const Directory& b, std::span<const std::byte> companion,
                                Re3TexProfile profile, unsigned image, unsigned resident_tail = 0)
{
    Re3TexComparison result{};
    result.version = a.header.version;
    result.format = a.header.format;
    const auto low = image_rows(a, image);
    const auto high = image_rows(b, image);
    require(resident_tail < low.size());
    const auto shared = low.size() - resident_tail;
    require(shared <= high.size());
    result.leading_mips = static_cast<std::uint32_t>(high.size() - shared);
    for (std::size_t i = 0; i < shared; ++i)
    {
        const auto& x = low[i];
        const auto& y = high[i + result.leading_mips];
        if (x.width != y.width || x.height != y.height || x.pitch != y.pitch || x.size != y.size)
            throw std::runtime_error("Incompatible shared RE3 mip dimensions.");
    }
    result.resident = describe_chain(a.header, low, resident);
    result.companion = describe_chain(b.header, high, companion);
    result.levels.resize(shared);
    describe_type(result, profile);
    return result;
}

void compare_image(Re3TexComparison& result, std::span<const std::byte> resident,
                   std::span<const std::byte> companion)
{
    for (std::size_t i = 0; i < result.levels.size(); ++i)
    {
        const auto& x = result.resident.levels[i];
        const auto& y = result.companion.levels[i + result.leading_mips];
        result.levels[i] = compare_mip(resident.subspan(x.offset, x.size),
                                       companion.subspan(y.offset, y.size), x, result.format);
        accumulate(result.totals, result.levels[i]);
    }
}
} // namespace

Re3TexComparison compare_re3_tex_pair(std::span<const std::byte> resident,
                                      std::span<const std::byte> companion, Re3TexProfile profile)
{
    if (profile != Re3TexProfile::Legacy && profile != Re3TexProfile::Rt)
        throw std::runtime_error("Unsupported RE3 texture profile.");
    const auto version = static_cast<std::uint32_t>(profile);
    // Pair layout restricts single images to tight 2D DXGI 71, 98 and 99.
    const auto a = read_directory(resident, version, TexStorage::Inline, LayoutUse::Pair);
    const auto b = read_directory(companion, version, TexStorage::Inline, LayoutUse::Pair);
    const auto& low = a.header;
    const auto& high = b.header;
    if (low.images != 1 || high.images != 1 || low.format != high.format ||
        !(low.flags & 1u) || high.flags != (low.flags & ~1u) ||
        high.mips <= low.mips || high.mips > low.mips + 3)
        throw std::runtime_error("Incompatible single-image RE3 texture chains.");
    auto result = describe_image(a, resident, b, companion, profile, 0);
    compare_image(result, resident, companion);
    return result;
}

Re3TexComparison compare_re3_rt_tex_overlap(std::span<const std::byte> resident,
                                           std::span<const std::byte> companion)
{
    const auto a = read_directory(resident, 34, TexStorage::Inline, LayoutUse::Pair);
    const auto b = read_directory(companion, 34, TexStorage::Inline, LayoutUse::Pair);
    const auto& low = a.header;
    const auto& high = b.header;
    if (low.images != 1 || high.images != 1 || low.format != 98 || high.format != 98 ||
        !(low.flags & 1u) || high.flags != (low.flags & ~1u) ||
        low.mips < 2 || high.mips != low.mips ||
        high.width != 2u * low.width || high.height != 2u * low.height)
        throw std::runtime_error("Expected equal-length RE3 RT BC7 UNORM chains with doubled dimensions.");

    // Equal counts hide the one-level shift. Keep both unmatched endpoints in
    // the validated directories and compare only low[0..N-2] with high[1..N-1].
    auto result = describe_image(a, resident, b, companion, Re3TexProfile::Rt, 0, 1);
    compare_image(result, resident, companion);
    return result;
}

Re3TexArrayComparison compare_re3_rt_tex_array_pair(std::span<const std::byte> resident,
                                                    std::span<const std::byte> companion)
{
    // Read the two inline directories without extending the strict pair inspector.
    const auto a = read_directory(resident, 34, TexStorage::Inline, LayoutUse::Document);
    const auto b = read_directory(companion, 34, TexStorage::Inline, LayoutUse::Document);
    const auto& low = a.header;
    const auto& high = b.header;
    if ((low.images != 32 && low.images != 64) || high.images != low.images ||
        low.format != 98 || high.format != 98 || low.depth != 1 || high.depth != 1 ||
        low.cube || high.cube || !(low.flags & 1u) || high.flags != (low.flags & ~1u) ||
        high.mips != low.mips + 2)
        throw std::runtime_error("Expected RE3 RT BC7 UNORM arrays with two extra mips per image.");

    // Finish both chains, even leading blocks of the last image, before decoding.
    Re3TexArrayComparison result{};
    result.images.reserve(low.images);
    for (unsigned i = 0; i < low.images; ++i)
        result.images.push_back(describe_image(a, resident, b, companion, Re3TexProfile::Rt, i));
    for (auto& image : result.images)
    {
        compare_image(image, resident, companion);
        accumulate(result.totals, image.totals);
    }
    return result;
}
} // namespace reclone::render
