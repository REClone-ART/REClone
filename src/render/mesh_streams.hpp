#pragma once

#include "reclone/core/binary_reader.hpp"
#include "reclone/render/re2_static_model.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace reclone::render::mesh_detail
{
using Bytes = std::span<const std::byte>;
using core::BinaryReader;

inline void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

// Every table is relative to the file. Check both ends before converting to
// size_t. Advance the lower bound only for physically consecutive sections.
inline BinaryReader section(Bytes bytes, std::uint64_t offset, std::uint64_t size)
{
    require(offset <= bytes.size() && size <= bytes.size() - offset, "Invalid asset section extent.");
    return BinaryReader(bytes.subspan(static_cast<std::size_t>(offset), static_cast<std::size_t>(size)));
}

inline std::string label(Bytes bytes, std::uint64_t offset, bool wide)
{
    require(offset < bytes.size() && (!wide || offset % 2 == 0), "Invalid asset string offset.");
    BinaryReader reader(bytes.subspan(static_cast<std::size_t>(offset)));
    std::string result;
    const auto unit = wide ? 2u : 1u;
    for (unsigned i = 0; i < 1024 && reader.remaining() >= unit; ++i)
    {
        const auto c = wide ? reader.read_u16() : reader.read_u8();
        if (c == 0 && !result.empty()) return result;
        require(c >= 32 && c <= 126, "Expected a nonempty ASCII asset label.");
        result.push_back(static_cast<char>(c));
    }
    throw std::runtime_error("Unterminated or oversized asset label.");
}

inline float scalar(BinaryReader& reader)
{
    const auto value = reader.read_f32();
    require(std::isfinite(value), "Nonfinite asset value.");
    return value;
}

inline Position position(BinaryReader& reader)
{
    return {scalar(reader), scalar(reader), scalar(reader)};
}

struct Geometry
{
    std::uint64_t elements;
    std::uint64_t vertices;
    std::uint64_t indices;
    std::uint32_t vertex_bytes;
    std::uint32_t index_bytes;
};

enum class MeshLayout { Legacy, Rt };

inline void check_aligned_end(Bytes mesh, std::uint64_t end, std::uint64_t aligned)
{
    require(end <= mesh.size() && aligned == (end + 15) / 16 * 16, "Unexpected mesh alignment.");
    auto padding = section(mesh, end, aligned - end);
    while (!padding.eof()) require(padding.read_u8() == 0, "Nonzero mesh padding.");
}

inline Geometry buffers(Bytes mesh, std::uint64_t offset, unsigned planes = 4,
                        MeshLayout layout = MeshLayout::Legacy)
{
    const bool rt = layout == MeshLayout::Rt;
    const auto header_size = rt ? 64u : 48u;
    auto info = section(mesh, offset, header_size);
    Geometry g{info.read_u64(), info.read_u64(), info.read_u64(), 0, 0};
    if (rt) require(info.read_u64() == 0, "Unsupported RT buffer extension.");
    g.vertex_bytes = info.read_u32();
    g.index_bytes = info.read_u32();
    require(info.read_u16() == planes && info.read_u16() == planes && g.elements >= offset + header_size,
            "Unsupported vertex element layout.");
    (void)section(mesh, g.elements, planes * 8);
    (void)section(mesh, g.vertices, g.vertex_bytes);
    (void)section(mesh, g.indices, g.index_bytes);
    require(g.elements + planes * 8 <= g.vertices && g.vertices + g.vertex_bytes <= g.indices && g.index_bytes % 2 == 0,
            "Overlapping or misaligned mesh buffers.");
    if (rt)
    {
        // Observed inline records have no secondary index buffer or blend data.
        require(info.read_u64() == 0 && info.read_i32() == -static_cast<std::int64_t>(g.vertices) &&
                info.read_u64() == 0, "Unsupported RT secondary buffers.");
        require(g.elements == offset + header_size && g.vertices == g.elements + planes * 8 &&
                g.indices == g.vertices + g.vertex_bytes, "Unexpected RT buffer gap.");
        check_aligned_end(mesh, g.indices + g.index_bytes, mesh.size());
    }
    return g;
}

inline float uv_component(BinaryReader& reader)
{
    // IEEE 754 binary16. Every finite value is exactly representable in float.
    const auto bits = reader.read_u16();
    const int exponent = (bits >> 10) & 31;
    const int fraction = bits & 1023;
    require(exponent != 31, "Nonfinite mesh texture coordinate.");
    const auto value = exponent == 0 ? std::ldexp(static_cast<float>(fraction), -24)
                                     : std::ldexp(static_cast<float>(1024 + fraction), exponent - 25);
    return (bits & 0x8000) ? -value : value;
}

inline std::array<float, 3> direction(BinaryReader& reader, std::array<std::int8_t, 4>& packed)
{
    for (auto& component : packed) component = reader.read_i8();
    // SNORM8 maps both -128 and -127 to -1. Preserve W separately.
    auto snorm = [](std::int8_t value) { return std::max(-1.0f, value / 127.0f); };
    return {snorm(packed[0]), snorm(packed[1]), snorm(packed[2])};
}

// Advance through each distinct LOD once, even if several table slots share it.
struct DrawReader
{
    BinaryReader indices;
    std::uint32_t vertices = 0;
    std::uint32_t vertex_limit;
    std::size_t slots;
    MeshLayout layout = MeshLayout::Legacy;

    void read(Bytes mesh, std::uint64_t lod, std::uint64_t limit,
              std::vector<StaticDraw>& draws, std::vector<std::uint16_t>& output);
};

inline void DrawReader::read(Bytes mesh, std::uint64_t lod, std::uint64_t limit,
                             std::vector<StaticDraw>& draws, std::vector<std::uint16_t>& output)
{
    const bool rt = layout == MeshLayout::Rt;
    const auto stride = rt ? 24u : 16u;
    auto level = section(mesh, lod, 16);
    const auto groups = level.read_u8();
    if (rt)
    {
        require(level.read_u8() == 0 && level.read_u16() == 0, "Unsupported RT LOD flags.");
        level.skip(4); // distance
    }
    else level.skip(7);
    const auto table = level.read_u64();
    if (rt) require(table == lod + 16, "Unexpected RT group table offset.");
    auto offsets = section(mesh, table, groups * 8);
    require(groups && table >= lod + 16, "Invalid LOD group table.");
    std::uint64_t end = table + groups * 8;
    for (unsigned group = 0; group < groups; ++group)
    {
        const auto start = offsets.read_u64();
        auto info = section(mesh, start, 16);
        const auto id = info.read_u8();
        const auto count = info.read_u8();
        if (rt) require(info.read_u16() == 0 && info.read_u32() == 0, "Unsupported RT group flags.");
        else info.skip(6);
        const auto vertex_count = info.read_u32();
        const auto index_count = info.read_u32();
        require(count && start >= end && vertex_count && vertex_count <= vertex_limit - vertices,
                "Invalid mesh group extent or vertex count.");
        if (rt)
        {
            if (group == 0) check_aligned_end(mesh, end, start);
            else require(start == end, "Unexpected RT group gap.");
        }
        auto rows = section(mesh, start + 16, count * stride);
        end = start + 16 + count * stride;
        require(end <= limit, "Mesh group overlaps next section.");
        const auto first = indices.position() / 2;
        for (unsigned j = 0; j < count; ++j)
        {
            const auto slot = rows.read_u16();
            require(slot < slots && rows.read_u16() == 0, "Invalid draw material or flags.");
            const auto size = rows.read_u32();
            const auto source = rows.read_u32();
            const auto base = rows.read_u32();
            if (rt) require(rows.read_u64() == 0, "Unsupported RT draw streaming offsets.");
            const auto next = j + 1 == count ? vertices + vertex_count :
                              section(mesh, start + 16 + (j + 1) * stride + 12, 4).read_u32();
            require((j || base == vertices) && base < next && next <= vertices + vertex_count,
                    "Invalid draw vertex range.");
            require(size && size % 3 == 0 && source == indices.position() / 2 && size <= indices.remaining() / 2,
                    "Invalid draw index range.");
            draws.push_back({id, slot, static_cast<std::uint32_t>(output.size()),
                         size, base, next - base});
            for (std::uint32_t k = 0; k < size; ++k)
            {
                const auto local = indices.read_u16();
                require(local < next - base, "Draw index outside local vertex range.");
                output.push_back(local);
            }
            // Source draws occupy an even number of words. Padding is not a triangle index.
            if (size % 2) require(indices.read_u16() == 0, "Nonzero draw padding.");
        }
        require(indices.position() / 2 - first == index_count, "Group index count mismatch.");
        vertices += vertex_count;
    }
    if (rt) require(end == limit, "Unexpected data after RT draw groups.");
}
} // namespace reclone::render::mesh_detail
