#include "reclone/render/re2_static_model.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/resource/game_profile.hpp"
#include "reclone/resource/format_versions.hpp"
#include "reclone/resource/path.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <utility>

namespace reclone::render
{
namespace
{
using Bytes = std::span<const std::byte>;
using core::BinaryReader;

void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

// Every table is relative to the file. Check both ends before converting to
// size_t. Advance the lower bound only for physically consecutive sections.
BinaryReader section(Bytes bytes, std::uint64_t offset, std::uint64_t size)
{
    require(offset <= bytes.size() && size <= bytes.size() - offset, "Invalid asset section extent.");
    return BinaryReader(bytes.subspan(static_cast<std::size_t>(offset), static_cast<std::size_t>(size)));
}

std::string label(Bytes bytes, std::uint64_t offset, bool wide)
{
    require(offset < bytes.size() && (!wide || offset % 2 == 0), "Invalid asset string offset.");
    BinaryReader reader(bytes.subspan(static_cast<std::size_t>(offset)));
    std::string result;
    for (unsigned i = 0; i < 1024; ++i)
    {
        const auto c = wide ? reader.read_u16() : reader.read_u8();
        if (c == 0 && !result.empty()) return result;
        require(c >= 32 && c <= 126, "Expected a nonempty ASCII asset label.");
        result.push_back(static_cast<char>(c));
    }
    throw std::runtime_error("Unterminated or oversized asset label.");
}

float scalar(BinaryReader& reader)
{
    const auto value = reader.read_f32();
    require(std::isfinite(value), "Nonfinite asset value.");
    return value;
}

Position position(BinaryReader& reader)
{
    return {scalar(reader), scalar(reader), scalar(reader)};
}

std::string resource_key(Bytes bytes, std::uint64_t offset, std::string_view suffix)
{
    auto path = resource::normalize_path(label(bytes, offset, true), resource::PathRoot::X64);
    if (suffix == ".tex" && path.ends_with(".rtex")) suffix = ".rtex";
    require(path.ends_with(suffix), "Unexpected RE2 material resource extension.");
    const auto version = resource::format_version("re2", suffix.substr(1));
    require(version.has_value(), "Unresolved RE2 material resource version.");
    path += "." + std::to_string(*version);
    return path;
}

} // namespace

std::vector<StaticMaterial> read_re2_materials(Bytes bytes)
{
    require(bytes.size() <= 16u * 1024 * 1024, "MDF exceeds inspection budget.");
    (void)resource::read_legacy_render_header("mdf2", 10, bytes, bytes.size());
    auto header = section(bytes, 4, 12);
    const auto revision = header.read_u16();
    const auto slots = header.read_u16();
    require(revision == 1 && slots && slots <= 255 && header.read_u64() == 0,
            "Unsupported MDF revision, material count or options.");
    const auto table_end = 16u + 64u * slots;
    auto rows = section(bytes, 16, table_end - 16);
    std::vector<StaticMaterial> result;
    std::set<std::string> material_names;
    std::uint64_t next_texture = table_end;
    std::uint64_t next_property = 0;
    std::uint64_t first_property = 0;
    std::uint64_t first_value = 0;
    std::uint64_t next_value = 0;
    std::uint64_t first_string = bytes.size();
    std::size_t entries = 0;
    for (unsigned i = 0; i < slots; ++i)
    {
        const auto name = rows.read_u64();
        rows.skip(4); // name hash
        const auto size = rows.read_u32();
        const auto properties = rows.read_u32();
        const auto textures = rows.read_u32();
        rows.skip(8); // shader type and flags
        const auto property_table = rows.read_u64();
        const auto texture_table = rows.read_u64();
        const auto values = rows.read_u64();
        const auto master = rows.read_u64();
        require(properties && properties <= 1024 && textures <= 256 && size % 4 == 0,
                "Unsupported material descriptor counts or size.");
        entries += properties + textures;
        require(entries <= 8192, "Material descriptor budget exceeded.");
        auto tex = section(bytes, texture_table, textures * 24);
        auto params = section(bytes, property_table, properties * 24);
        const auto data = section(bytes, values, size);
        if (!i)
        {
            first_property = property_table;
            first_value = values;
        }
        if (!textures)
        {
            // A textureless row shares the next descriptor cursor. A zeroed count
            // must not silently skip an existing block of texture descriptors.
            const auto next = i + 1 == slots ? first_property :
                section(bytes, 16 + (i + 1) * 64 + 40, 8).read_u64();
            require(texture_table == next_texture && texture_table == next,
                    "Inconsistent empty MDF texture table.");
        }
        require(texture_table >= next_texture && property_table >= next_property && values >= next_value,
                "Overlapping or unordered MDF tables.");
        next_texture = texture_table + textures * 24;
        next_property = property_table + properties * 24;
        next_value = values + size;
        first_string = std::min({first_string, name, master});
        require(first_value <= bytes.size(), "Invalid MDF parameter storage.");
        const auto strings = bytes.first(static_cast<std::size_t>(first_value));
        StaticMaterial material{i, label(strings, name, true),
                                resource_key(strings, master, ".mmtr"), {}, {}};
        for (std::uint32_t t = 0; t < textures; ++t)
        {
            const auto type = tex.read_u64();
            tex.skip(8);
            const auto path = tex.read_u64();
            first_string = std::min({first_string, type, path});
            const auto inserted = material.textures.emplace(label(strings, type, true),
                                                             resource_key(strings, path, ".tex"));
            require(inserted.second, "Duplicate material texture slot.");
        }
        for (std::uint32_t p = 0; p < properties; ++p)
        {
            const auto key = params.read_u64();
            first_string = std::min(first_string, key);
            params.skip(8);
            // MDF2.10 stores the count before the relative byte offset.
            const auto count = params.read_u32();
            const auto relative = params.read_u32();
            require(count && count <= 4 && relative % 4 == 0 && relative <= data.size() &&
                    count <= (data.size() - relative) / 4, "Invalid MDF parameter range.");
            auto floats = section(bytes, values + relative, count * 4);
            auto [entry, unique] = material.parameters.try_emplace(label(strings, key, true));
            require(unique, "Duplicate material parameter.");
            for (std::uint32_t c = 0; c < count; ++c) entry->second.push_back(scalar(floats));
        }
        require(material_names.insert(material.name).second, "Ambiguous MDF material name.");
        result.push_back(std::move(material));
    }
    require(next_texture <= first_property && next_property <= first_string,
            "MDF descriptor regions overlap.");
    return result;
}

namespace
{
void bind_materials(Re2StaticModel& model, Bytes mesh, Bytes mdf, std::uint8_t count,
                    std::uint64_t remap, std::uint64_t names, std::uint64_t buffer)
{
    auto materials = read_re2_materials(mdf);
    require(materials.size() == count, "Mesh and MDF material counts differ.");
    auto table = section(mesh, remap, count * 2);
    auto offsets = section(mesh, names, count * 8);
    require(remap + count * 2 <= names && names + count * 8 <= buffer && buffer <= mesh.size(),
            "Invalid mesh name table order.");
    std::vector<std::string> labels;
    for (unsigned i = 0; i < count; ++i)
    {
        const auto offset = offsets.read_u64();
        require(offset >= names + count * 8, "Mesh label overlaps name table.");
        labels.push_back(label(mesh.first(static_cast<std::size_t>(buffer)), offset, false));
    }
    std::map<std::string, std::size_t> by_name;
    for (const auto& material : materials)
        by_name.emplace(material.name, material.mdf_index);
    for (unsigned i = 0; i < count; ++i)
    {
        const auto index = table.read_u16();
        require(index < count, "Invalid mesh material name index.");
        const auto it = by_name.find(labels[index]);
        require(it != by_name.end(), "Mesh material name missing or reused in MDF.");
        model.materials.push_back(std::move(materials[it->second]));
        by_name.erase(it);
    }
}

struct Geometry
{
    std::uint64_t elements;
    std::uint64_t vertices;
    std::uint64_t indices;
    std::uint32_t vertex_bytes;
    std::uint32_t index_bytes;
};

Geometry buffers(Bytes mesh, std::uint64_t offset)
{
    auto info = section(mesh, offset, 48);
    Geometry g{info.read_u64(), info.read_u64(), info.read_u64(), info.read_u32(), info.read_u32()};
    require(info.read_u16() == 4 && info.read_u16() == 4 && g.elements >= offset + 48,
            "Unsupported vertex element layout.");
    (void)section(mesh, g.elements, 32);
    (void)section(mesh, g.vertices, g.vertex_bytes);
    (void)section(mesh, g.indices, g.index_bytes);
    require(g.elements + 32 <= g.vertices && g.vertices + g.vertex_bytes <= g.indices && g.index_bytes % 2 == 0,
            "Overlapping or misaligned mesh buffers.");
    return g;
}

float uv_component(BinaryReader& reader)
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

std::array<float, 3> direction(BinaryReader& reader, std::array<std::int8_t, 4>& packed)
{
    for (auto& component : packed) component = reader.read_i8();
    // SNORM8 maps both -128 and -127 to -1. Preserve W separately.
    auto snorm = [](std::int8_t value) { return std::max(-1.0f, value / 127.0f); };
    return {snorm(packed[0]), snorm(packed[1]), snorm(packed[2])};
}

void read_vertices(Re2StaticModel& model, Bytes mesh, const Geometry& g,
                   std::uint32_t vertices, Position minimum, Position maximum)
{
    auto streams = section(mesh, g.elements, 32);
    constexpr std::array<unsigned, 4> strides{12, 8, 4, 4};
    std::uint64_t extent = 0;
    for (unsigned i = 0; i < strides.size(); ++i)
    {
        require(streams.read_u16() == i && streams.read_u16() == strides[i] && streams.read_u32() == extent,
                "Invalid vertex plane order, stride or offset.");
        extent += std::uint64_t{vertices} * strides[i];
    }
    require(extent <= g.vertex_bytes && g.vertex_bytes - extent < 16, "Vertex data size mismatch.");
    auto reader = section(mesh, g.vertices, extent);
    model.positions.reserve(vertices);
    for (std::uint32_t i = 0; i < vertices; ++i)
    {
        const auto point = position(reader);
        if (i == 0) model.minimum = model.maximum = point;
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            model.minimum[axis] = std::min(model.minimum[axis], point[axis]);
            model.maximum[axis] = std::max(model.maximum[axis], point[axis]);
            require(minimum[axis] <= point[axis] && point[axis] <= maximum[axis],
                    "Position outside mesh bounds.");
        }
        model.positions.push_back(point);
    }

    // The four planes span the entire mesh, including all groups and draws.
    model.attributes.resize(vertices);
    for (auto& vertex : model.attributes)
    {
        vertex.normal = direction(reader, vertex.packed_normal);
        vertex.tangent = direction(reader, vertex.packed_tangent);
    }
    for (auto& vertex : model.attributes)
        vertex.uv0 = {uv_component(reader), uv_component(reader)};
    for (auto& vertex : model.attributes)
        vertex.uv1 = {uv_component(reader), uv_component(reader)};
}

std::uint32_t read_draws(Re2StaticModel& model, Bytes mesh, std::uint64_t lod, std::uint64_t remap,
                         const Geometry& g, std::uint16_t draw_count)
{
    auto level = section(mesh, lod, 16);
    const auto groups = level.read_u8();
    level.skip(7);
    const auto table = level.read_u64();
    auto offsets = section(mesh, table, groups * 8);
    require(groups && table >= lod + 16, "Invalid LOD group table.");
    auto indices = section(mesh, g.indices, g.index_bytes);
    std::uint64_t end = table + groups * 8;
    std::uint32_t vertices = 0;
    for (unsigned group = 0; group < groups; ++group)
    {
        const auto start = offsets.read_u64();
        auto info = section(mesh, start, 16);
        const auto id = info.read_u8();
        const auto count = info.read_u8();
        info.skip(6);
        const auto vertex_count = info.read_u32();
        const auto index_count = info.read_u32();
        require(count && start >= end && vertex_count && vertex_count <= g.vertex_bytes / 28 - vertices,
                "Invalid mesh group extent or vertex count.");
        auto rows = section(mesh, start + 16, count * 16);
        end = start + 16 + count * 16;
        require(end <= remap, "Mesh group overlaps material table.");
        const auto first = indices.position() / 2;
        for (unsigned j = 0; j < count; ++j)
        {
            const auto slot = rows.read_u16();
            require(slot < model.materials.size() && rows.read_u16() == 0, "Invalid draw material or flags.");
            const auto size = rows.read_u32();
            const auto source = rows.read_u32();
            const auto base = rows.read_u32();
            const auto next = j + 1 == count ? vertices + vertex_count :
                              section(mesh, start + 16 + (j + 1) * 16 + 12, 4).read_u32();
            require((j || base == vertices) && base < next && next <= vertices + vertex_count,
                    "Invalid draw vertex range.");
            require(size && size % 3 == 0 && source == indices.position() / 2 && size <= indices.remaining() / 2,
                    "Invalid draw index range.");
            model.draws.push_back({id, slot, static_cast<std::uint32_t>(model.indices.size()),
                                   size, base, next - base});
            for (std::uint32_t k = 0; k < size; ++k)
            {
                const auto local = indices.read_u16();
                require(local < next - base, "Draw index outside local vertex range.");
                model.indices.push_back(local);
            }
            // Source draws occupy an even number of words. Padding is not a triangle index.
            if (size % 2) require(indices.read_u16() == 0, "Nonzero draw padding.");
        }
        require(indices.position() / 2 - first == index_count, "Group index count mismatch.");
        vertices += vertex_count;
    }
    require(indices.eof() && model.draws.size() == draw_count, "Unaccounted draw or index data.");
    return vertices;
}
} // namespace

Re2StaticModel read_re2_static_model(Bytes mesh, Bytes mdf)
{
    require(mesh.size() <= 128u * 1024 * 1024 && mdf.size() <= 16u * 1024 * 1024,
            "Static model exceeds inspection budget.");
    (void)resource::read_legacy_render_header("mesh", 1808312334, mesh, mesh.size());
    auto header = section(mesh, 16, 120);
    require(header.read_u16() == 0, "Unsupported mesh flags.");
    const auto names = header.read_u16();
    header.skip(4);
    const auto layout = header.read_u64();
    for (unsigned i = 0; i < 6; ++i)
        require(header.read_u64() == 0, "Unsupported auxiliary or animated mesh section.");
    const auto buffer = header.read_u64();
    require(header.read_u64() == 0, "Unsupported mesh float section.");
    const auto remap = header.read_u64();
    require(header.read_u64() == 0 && header.read_u64() == 0, "Unsupported named mesh section.");
    const auto strings = header.read_u64();
    auto data = section(mesh, layout, 72);
    require(layout >= 136 && data.read_u8() == 1, "Expected exactly one mesh LOD.");
    const auto slots = data.read_u8();
    require(slots && names == slots && data.read_u8() == 2 && data.read_u8() == 1,
            "Unsupported static mesh layout.");
    const auto draws = data.read_u16();
    require(draws && data.read_u8() == 0, "Expected 16-bit mesh indices.");
    data.skip(25); // reserved byte, legacy word and bounding sphere
    const auto minimum = position(data);
    data.skip(4);
    const auto maximum = position(data);
    data.skip(4);
    const auto lod_table = data.read_u64();
    const auto lod = section(mesh, lod_table, 8).read_u64();
    require(lod_table >= layout + 72 && lod >= lod_table + 8, "Invalid mesh LOD offsets.");

    Re2StaticModel model{};
    bind_materials(model, mesh, mdf, slots, remap, strings, buffer);
    const auto geometry = buffers(mesh, buffer);
    const auto vertices = read_draws(model, mesh, lod, remap, geometry, draws);
    read_vertices(model, mesh, geometry, vertices, minimum, maximum);
    return model;
}
} // namespace reclone::render
