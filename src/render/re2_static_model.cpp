#include "reclone/render/re2_static_model.hpp"
#include "reclone/render/mdf2.hpp"
#include "mdf2_reasy.hpp"
#include "material_keys.hpp"
#include "mesh_streams.hpp"
#include "reclone/core/binary_writer.hpp"
#include "reclone/resource/game_profile.hpp"
#include "reclone/resource/format_versions.hpp"
#include "reclone/resource/path.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

namespace reclone::render
{
namespace
{
using namespace mesh_detail;

constexpr StaticLayout layouts[] = {
    {StaticProfile::Re2Legacy, 1808312334, 10, "re2"},
    {StaticProfile::Re3Legacy, 1902042334, 13, "re3"},
    {StaticProfile::Dmc5Legacy, 1808282334, 10, "dmc5"},
};

std::string resource_key(std::string_view reference, std::string_view suffix, std::string_view game,
                         Mdf2Inspection* inspection)
{
    auto path = resource::normalize_path(reference,
                                         (game == "re2" || game == "dmc5" || game == "re7") ?
                                             resource::PathRoot::X64 : resource::PathRoot::Stm);
    if (suffix == ".tex" && path.ends_with(".rtex")) suffix = ".rtex";
    if (suffix == ".mmtr" && path.ends_with(".mmtrs") && inspection &&
        inspection->profile == resource::Mdf2Profile::Sf6Reasy) suffix = ".mmtrs";
    require(path.ends_with(suffix), "Unexpected material resource extension.");
    if (inspection)
    {
        const auto& route = *resource::find_mdf2_route(inspection->profile);
        if (route.inspection_only())
        {
            // Version candidates belong to the selected build. Never reduce
            // the set based on membership in an optional path dictionary.
            auto [entry, added] = inspection->key_candidates.try_emplace(path);
            if (!added) return path;
            if (game == "sf6")
                entry->second = mdf2_detail::sf6_candidates(path, suffix.substr(1));
            else
            {
                const auto& versions = route.dependencies;
                const auto version = suffix == ".mmtr" ? versions.mmtr :
                                     suffix == ".rtex" ? versions.rtex : versions.tex;
                entry->second.push_back(mdf2_detail::versioned_key(path, version));
                if (suffix == ".mmtr" && versions.alternate_mmtr)
                    entry->second.push_back(mdf2_detail::versioned_key(path, versions.alternate_mmtr));
            }
            return path;
        }
    }
    const auto version = resource::format_version(game, suffix.substr(1));
    require(version.has_value(), "Unresolved material resource version.");
    return mdf2_detail::versioned_key(path, *version);
}

const resource::Mdf2Route& material_route(std::uint32_t suffix, resource::Mdf2Profile profile)
{
    const auto* route = resource::find_mdf2_route(profile);
    require(route && route->suffix == suffix, "MDF2 suffix does not match the selected profile.");
    return *route;
}

struct ParameterTarget
{
    std::string_view material, property;
    std::uint32_t component;
    std::optional<std::size_t> offset{};
    float observed{};
};

constexpr std::uint32_t gpbf_stride = 32;
constexpr std::uint32_t descriptor_limit = 8192;

// From .40 the packed writer reuses the first empty pointer of each
// table kind. An alias never advances or rewinds the physical cursor.
struct TableCursor
{
    std::uint64_t next{};
    std::optional<std::uint64_t> first_empty{};

    // The caller has already checked the span against the file.
    void consume(std::uint64_t offset, std::uint64_t size, bool exact, bool share_empty)
    {
        if (!size && share_empty)
        {
            if (!first_empty) first_empty = next;
            require(offset == *first_empty, "Invalid shared empty MDF2 table pointer.");
            return;
        }
        require(exact ? offset == next : offset >= next, "Inconsistent MDF descriptor counts or order.");
        next = offset + size;
    }
};

// The SF6 Viewer pads each table and each value block to 16 bytes.
// Check the extent before advancing, including the last block at EOF.
std::uint64_t aligned_end(Bytes bytes, std::uint64_t end)
{
    const auto gap = (16 - end % 16) % 16;
    auto padding = section(bytes, end, gap);
    while (!padding.eof()) require(padding.read_u8() == 0, "Nonzero MDF2 alignment padding.");
    return end + gap;
}

// Every label in a file shares the same upper bound, the first value
// block. During layout inspection, decode exact aliases only once.
struct MaterialStrings
{
    std::uint64_t first;
    bool cache;
    std::map<std::uint64_t, std::string> labels;

    std::string read(Bytes before_values, std::uint64_t offset, bool allow_empty = false)
    {
        first = std::min(first, offset);
        // Never cache an empty name. A slot or property aliasing these bytes
        // still needs to pass the ordinary nonempty label check.
        if (allow_empty && offset != 0 && offset % 2 == 0 && section(before_values, offset, 2).read_u16() == 0)
            return {};
        if (!cache) return label(before_values, offset, true);
        auto [it, added] = labels.try_emplace(offset);
        if (added) it->second = label(before_values, offset, true);
        return it->second;
    }

    // The caller has bounded the pool after the descriptor tables. Reused
    // pointers and unreferenced string copies may occur between labels.
    void check_starts(Bytes before_values, std::uint64_t pool) const
    {
        for (const auto& entry : labels)
            require(entry.first == pool || section(before_values, entry.first - 2, 2).read_u16() == 0,
                    "MDF2 string starts inside another label.");
    }
};

// Only inspect after validating the complete directory and value boundaries.
// The first string may be referenced exclusively by a GPBF record.
void inspect_gpbf(Bytes before_values, std::span<Mdf2MaterialRecord> rows,
                  std::uint64_t pool, MaterialStrings& strings, bool viewer)
{
    for (auto& row : rows)
    {
        row.gpbf.reserve(row.gpbf_counts[0]);
        for (std::uint32_t i = 0; i < row.gpbf_counts[0]; ++i)
        {
            const auto offset = row.gpbf_offset + i * gpbf_stride;
            auto pair = section(before_values, offset, gpbf_stride);
            const auto name = pair.read_u64();
            const std::array hashes{pair.read_u32(), pair.read_u32()};
            const auto path = pair.read_u64();
            const std::array words{pair.read_u32(), pair.read_u32()};
            require(name >= pool && path >= pool, "MDF2 string outside the GPBF string pool.");
            row.gpbf.push_back({offset, name, path, hashes, words,
                                strings.read(before_values, name), strings.read(before_values, path)});
        }
    }
    require(strings.first == pool, "Unexpected gap after the MDF2 GPBF records.");
    if (!viewer) return strings.check_starts(before_values, pool);
    // The viewer emits a contiguous pool of referenced strings.
    auto cursor = pool;
    for (const auto& [offset, text] : strings.labels)
    {
        require(offset == cursor, "Gap in the SF6 MDF2 string pool.");
        cursor = offset + 2 * (text.size() + 1);
    }
    require(aligned_end(before_values, cursor) == before_values.size(),
            "Unexpected SF6 MDF2 string pool extent.");
}

struct MaterialReadOptions
{
    ParameterTarget* target{};
    Mdf2Inspection* inspection{};
    bool allow_propertyless_re3{};
};

std::vector<StaticMaterial> read_materials(Bytes bytes, std::uint32_t version,
                                           std::string_view game, MaterialReadOptions options = {})
{
    const auto [target, inspection, allow_propertyless_re3] = options;
    const auto* route = inspection ? &material_route(version, inspection->profile) : nullptr;
    const auto material_stride = route ? route->row_size : resource::mdf2_row_size(version);
    const bool legacy_layout = route && route->profile == resource::Mdf2Profile::Re3Legacy;
    const bool viewer = route && route->profile == resource::Mdf2Profile::Sf6Viewer;
    const bool reasy = route && route->packed();
    const bool wots = route && route->profile == resource::Mdf2Profile::OnimushaWots;
    const bool has_gpbf = version >= 19;
    const bool has_lods = version >= 31;
    const bool offset_first = version >= 13;
    const bool consecutive = has_gpbf || reasy;
    const bool exact_tables = consecutive || legacy_layout || target;
    const bool share_empty = reasy && version >= 40;
    constexpr auto property_stride = 24u;
    const auto texture_stride = offset_first ? 32u : 24u;
    require(bytes.size() <= 16u * 1024 * 1024, "MDF exceeds inspection budget.");
    // Explicit packed profiles need their own stride. Suffix-only header
    // identification cannot establish it for the two .51 layouts.
    auto header = section(bytes, 0, 16);
    require(header.read_u32() == 0x0046444d, "Invalid MDF signature.");
    const auto revision = header.read_u16();
    const auto slots = header.read_u16();
    require(revision == 1 && slots && slots <= 255 && header.read_u64() == 0,
            "Unsupported MDF revision, material count or options.");
    if (inspection)
    {
        inspection->suffix = version;
        inspection->revision = revision;
        inspection->size = bytes.size();
        inspection->rows.reserve(slots);
    }
    const auto table_end = 16u + material_stride * slots;
    auto rows = section(bytes, 16, table_end - 16);
    std::vector<StaticMaterial> result;
    std::set<std::string> material_names;
    TableCursor texture_cursor{viewer ? aligned_end(bytes, table_end) : table_end};
    TableCursor property_cursor, gpbf_cursor;
    std::uint64_t first_property = 0;
    std::uint64_t first_value = 0;
    std::uint64_t next_value = 0;
    MaterialStrings strings{bytes.size(), inspection != nullptr, {}};
    std::uint64_t first_gpbf = 0;
    std::size_t entries = 0;
    for (unsigned i = 0; i < slots; ++i)
    {
        const auto name = rows.read_u64();
        const auto name_hash = rows.read_u32();
        std::optional<std::uint64_t> re7_unknown, flags2;
        std::optional<std::uint32_t> parameter_value_count;
        if (version == 6) re7_unknown = rows.read_u64();
        const auto size = rows.read_u32();
        const auto properties = rows.read_u32();
        if (wots) parameter_value_count = rows.read_u32();
        const auto textures = rows.read_u32();
        std::array<std::uint32_t, 2> gpbf_counts{};
        if (has_gpbf)
        {
            gpbf_counts = {rows.read_u32(), rows.read_u32()};
            require(gpbf_counts[0] == gpbf_counts[1], "Mismatched MDF2 GPBF counts.");
            // The two proposed orders in 80-byte rows agree for one pair.
            require(gpbf_counts[0] <= (has_lods ? descriptor_limit : 1u),
                    "Unsupported MDF2 GPBF pair count or ordering.");
            require(!gpbf_counts[0] || (inspection && !target),
                    "Nonempty MDF2 GPBF requires layout inspection.");
        }
        Mdf2ShaderFields extra{};
        if (has_lods) extra.bake_count = rows.read_u32();
        const auto shader_type = rows.read_u32();
        const auto flags = rows.read_u32();
        if (has_lods)
        {
            extra.flags_b = rows.read_u32();
            if (version == 51 && !wots) flags2 = rows.read_u64();
            extra.shader_lods = rows.read_u32();
        }
        const auto property_table = rows.read_u64();
        const auto texture_table = rows.read_u64();
        const auto gpbf_offset = has_gpbf ? rows.read_u64() : 0;
        if (has_gpbf)
        {
            if (!i) gpbf_cursor.next = first_gpbf = gpbf_offset;
            const auto length = gpbf_counts[0] * gpbf_stride;
            // Packed 100- and 108-byte rows can leave the table at 4 mod 8.
            const auto alignment = viewer ? 16u : reasy ? 4u : 8u;
            require(gpbf_offset % alignment == 0 &&
                    gpbf_offset <= bytes.size() && length <= bytes.size() - gpbf_offset,
                    "Invalid MDF2 GPBF table extent.");
            gpbf_cursor.consume(gpbf_offset, length, true, share_empty);
        }
        const auto values = rows.read_u64();
        const auto master = rows.read_u64();
        if (has_lods)
        {
            extra.lod_redirect = rows.read_u64();
            if (viewer)
                require(!extra.bake_count && !extra.shader_lods && !extra.lod_redirect,
                        "Unsupported SF6 Viewer bake or shader LOD data.");
            require(extra.shader_lods <= descriptor_limit, "MDF2 shader LOD count exceeds budget.");
        }
        // The standalone RE3 legacy and RT cases have one named row and
        // two adjacent strings. Only the RT row has a GPBF directory.
        const bool empty_rt = version == 21 && !gpbf_counts[0] && gpbf_offset == table_end;
        const bool empty_legacy = version == 13 && (allow_propertyless_re3 || legacy_layout);
        const bool empty = (empty_legacy || empty_rt) && slots == 1 && !properties && !textures && !size &&
                           name == table_end && texture_table == table_end && property_table == table_end &&
                           values == bytes.size();
        const bool packed_empty = reasy && route->profile != resource::Mdf2Profile::Sf6Reasy;
        require((properties || empty || packed_empty) && properties <= 1024 && textures <= 256 && size % 4 == 0,
                "Unsupported material descriptor counts or size.");
        entries += properties + textures + gpbf_counts[0] + extra.shader_lods;
        require(entries <= descriptor_limit, "Material descriptor budget exceeded.");
        auto tex = section(bytes, texture_table, textures * texture_stride);
        auto params = section(bytes, property_table, properties * property_stride);
        const auto data = section(bytes, values, size);
        if (!i)
        {
            property_cursor.next = first_property = property_table;
            first_value = values;
        }
        texture_cursor.consume(texture_table, textures * texture_stride, exact_tables || !textures, share_empty);
        property_cursor.consume(property_table, properties * property_stride, exact_tables, share_empty);
        if (consecutive || legacy_layout)
            require(values % (viewer ? 16 : 2) == 0 && (!i || values == next_value), "Invalid MDF2 value block.");
        if (!textures && !consecutive)
        {
            // A textureless row shares the next descriptor cursor. A zeroed count
            // must not silently skip an existing block of texture descriptors.
            const auto next = i + 1 == slots ? first_property :
                section(bytes, 16 + (i + 1) * 64 + 40, 8).read_u64();
            require(texture_table == next,
                    "Inconsistent empty MDF texture table.");
        }
        require(values >= next_value, "Overlapping or unordered MDF values.");
        next_value = values + size;
        if (viewer) next_value = aligned_end(bytes, next_value);
        require(first_value <= bytes.size(), "Invalid MDF parameter storage.");
        const auto before_values = bytes.first(static_cast<std::size_t>(first_value));
        const auto master_path = strings.read(before_values, master);
        // Single-row Resistance files can start the packed pool with a
        // UTF-16 terminator. The master immediately follows that code unit.
        constexpr auto empty_name_hash = 0x81f16f39u; // Murmur3 of zero bytes, seed 0xffffffff.
        const bool allow_empty_name = route && route->profile == resource::Mdf2Profile::Resistance &&
            slots == 1 && name_hash == empty_name_hash && name == property_cursor.next && master == name + 2;
        StaticMaterial material{i, strings.read(before_values, name, allow_empty_name),
                                resource_key(master_path, ".mmtr", game, inspection), {}, {},
                                name_hash, shader_type, flags};
        if (empty)
            require(master == name + 2 * (material.name.size() + 1) &&
                    values == master + 2 * (master_path.size() + 1),
                    empty_legacy ? "Inconsistent empty MDF2.13 string pool." : "Inconsistent empty MDF2.21 string pool.");
        Mdf2MaterialRecord* record = nullptr;
        if (inspection)
        {
            inspection->rows.push_back({16u + i * material_stride, name, master, texture_table,
                property_table, gpbf_offset, values, size, master_path, {}, {}, gpbf_counts, {}});
            record = &inspection->rows.back();
            if (has_lods) record->sf6 = extra;
            record->re7_unknown = re7_unknown;
            record->parameter_value_count = parameter_value_count;
            record->flags2 = flags2;
            record->textures.reserve(textures);
            record->properties.reserve(properties);
        }
        for (std::uint32_t t = 0; t < textures; ++t)
        {
            const auto type = tex.read_u64();
            const std::array hashes{tex.read_u32(), tex.read_u32()};
            const auto path = tex.read_u64();
            std::int32_t locked{};
            if (offset_first)
            {
                locked = tex.read_i32();
                require((reasy || !locked) && tex.read_u32() == 0, "Unsupported MDF texture extension.");
            }
            const auto reference = strings.read(before_values, path);
            const auto [slot, unique] = material.textures.emplace(
                strings.read(before_values, type), resource_key(reference, ".tex", game, inspection));
            require(unique, "Duplicate material texture slot.");
            if (record)
                record->textures.push_back({texture_table + t * texture_stride, type, path,
                                            hashes, slot->first, reference, locked});
        }
        // Legacy inspection allows aliases. The extended rows and all
        // edits require disjoint spans, including in rows other than the target.
        const bool check_ranges = consecutive || target != nullptr;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> ranges;
        if (check_ranges)
        {
            // The UTF-16 pool can end at 2 mod 4. Floats are byte-encoded
            // and aligned relative to the value region, not the file.
            require(first_value % 2 == 0 && (values - first_value) % 4 == 0,
                    "Unaligned MDF parameter block.");
            ranges.reserve(properties);
        }
        for (std::uint32_t p = 0; p < properties; ++p)
        {
            const auto key = params.read_u64();
            const std::array hashes{params.read_u32(), params.read_u32()};
            // Before .13 the second word is entirely the property offset.
            // Only later packed descriptors have a lock above the count.
            const auto first = params.read_u32();
            const auto second = params.read_u32();
            const auto count = !offset_first ? first : reasy ? second & 0xffffu : second;
            const auto relative = offset_first ? first : second;
            const auto lock = static_cast<std::uint16_t>(offset_first && reasy ? second >> 16 : 0u);
            require(count && count <= 4 && relative % 4 == 0 && relative <= data.size() &&
                    count <= (data.size() - relative) / 4, "Invalid MDF parameter range.");
            auto floats = section(bytes, values + relative, count * 4);
            auto [entry, unique] = material.parameters.try_emplace(strings.read(before_values, key));
            require(unique, "Duplicate material parameter.");
            if (record)
                record->properties.push_back({property_table + p * property_stride, key,
                                              hashes, relative, entry->first, lock});
            for (std::uint32_t c = 0; c < count; ++c) entry->second.push_back(scalar(floats));
            if (check_ranges) ranges.emplace_back(relative, relative + count * 4);
            if (target && target->material == material.name && target->property == entry->first)
            {
                require(target->component < count, "MDF component outside property.");
                target->offset = static_cast<std::size_t>(values + relative + target->component * 4);
                target->observed = entry->second[target->component];
            }
        }
        if (check_ranges)
        {
            std::ranges::sort(ranges);
            for (std::size_t j = 1; j < ranges.size(); ++j)
                require(ranges[j - 1].second <= ranges[j].first, "Overlapping MDF parameter values.");
        }
        require(material_names.insert(material.name).second, "Ambiguous MDF material name.");
        result.push_back(std::move(material));
    }
    const auto next_texture = texture_cursor.next;
    const auto next_property = property_cursor.next;
    if (consecutive)
    {
        const auto property_end = viewer ? aligned_end(bytes, next_property) : next_property;
        const auto pool = has_gpbf ? gpbf_cursor.next : property_end;
        require(next_texture == first_property && (!has_gpbf || property_end == first_gpbf) &&
                pool <= strings.first && (reasy || next_value == bytes.size()), "Invalid MDF2 table endpoints.");
        if ((viewer || reasy || first_gpbf != pool) && inspection)
            inspect_gpbf(bytes.first(static_cast<std::size_t>(first_value)), inspection->rows,
                         pool, strings, viewer);
        else
            require(pool == strings.first, "Invalid empty MDF2 GPBF endpoint.");
    }
    require(next_texture <= first_property && next_property <= strings.first,
            "MDF descriptor regions overlap.");
    // Short padding before the string pool is allowed. A whole unclaimed
    // descriptor could conceal an alias of the word about to be written.
    if (exact_tables && !consecutive)
        require(next_texture == first_property && strings.first - next_property < property_stride,
                "MDF descriptor count leaves an unclaimed record.");
    if (legacy_layout)
    {
        require(next_value == bytes.size(), "Unexpected RE3 legacy MDF2 value endpoint.");
        strings.check_starts(bytes.first(static_cast<std::size_t>(first_value)), next_property);
    }
    return result;
}

std::vector<StaticMaterial> in_mesh_order(std::vector<StaticMaterial> materials,
                                          std::span<const std::string> slots)
{
    require(materials.size() == slots.size(), "Mesh and MDF material counts differ.");
    std::map<std::string, std::size_t> by_name;
    for (const auto& material : materials)
        by_name.emplace(material.name, material.mdf_index);
    std::vector<StaticMaterial> ordered;
    ordered.reserve(slots.size());
    for (const auto& name : slots)
    {
        const auto it = by_name.find(name);
        require(it != by_name.end(), "Mesh material name missing or reused in MDF.");
        ordered.push_back(std::move(materials[it->second]));
        by_name.erase(it);
    }
    return ordered;
}
} // namespace

const StaticLayout& static_layout(StaticProfile profile)
{
    for (const auto& entry : layouts)
        if (entry.profile == profile) return entry;
    throw std::runtime_error("Unsupported static model profile.");
}

StaticProfile static_profile(std::uint32_t mesh_suffix, std::uint32_t mdf_suffix)
{
    const StaticLayout* match = nullptr;
    for (const auto& entry : layouts)
    {
        if (entry.mesh != mesh_suffix || entry.mdf != mdf_suffix) continue;
        require(!match, "Ambiguous static MESH/MDF2 pair.");
        match = &entry;
    }
    require(match != nullptr, "Unsupported static MESH/MDF2 pair.");
    return match->profile;
}

std::vector<StaticMaterial> read_legacy_materials(Bytes bytes, StaticProfile profile)
{
    const auto& entry = static_layout(profile);
    return read_materials(bytes, entry.mdf, entry.game,
                          {.allow_propertyless_re3 = profile == StaticProfile::Re3Legacy});
}

namespace
{
std::vector<std::byte> write_parameter(Bytes mdf, std::uint32_t version,
    std::string_view game, std::string_view material, std::string_view property,
    std::uint32_t component, float value)
{
    require(std::isfinite(value), "Expected a finite MDF parameter value.");
    const auto locate = [&](Bytes file) {
        ParameterTarget target{material, property, component};
        // Read to completion before using the offset. A later descriptor may
        // invalidate the selected span or repeat its material name.
        (void)read_materials(file, version, game, {.target = &target});
        require(target.offset.has_value(), "MDF material or property not found.");
        return target;
    };
    const auto offset = *locate(mdf).offset;
    std::vector<std::byte> result(mdf.begin(), mdf.end());
    core::BinaryWriter writer{std::span(result).subspan(offset, 4)};
    writer.write_f32(value);

    const auto reopened = locate(result);
    require(reopened.offset == offset &&
            std::bit_cast<std::uint32_t>(reopened.observed) == std::bit_cast<std::uint32_t>(value),
            "Reopened MDF parameter differs.");
    return result;
}

} // namespace

std::vector<std::byte> write_legacy_mdf2_parameter(Bytes mdf, std::uint32_t mdf_suffix,
    StaticProfile profile, std::string_view material, std::string_view property,
    std::uint32_t component, float value)
{
    const auto& layout = static_layout(profile);
    require(mdf_suffix == layout.mdf && (mdf_suffix == 10 || mdf_suffix == 13),
            "MDF suffix does not match the selected legacy profile.");
    return write_parameter(mdf, layout.mdf, layout.game, material, property, component, value);
}

std::vector<std::byte> write_re3_rt_mdf2_parameter(Bytes mdf, std::uint32_t mdf_suffix,
    std::string_view material, std::string_view property, std::uint32_t component, float value)
{
    require(mdf_suffix == 21, "Expected RE3 RT MDF2.21.");
    return write_parameter(mdf, mdf_suffix, "re3rt", material, property, component, value);
}

std::vector<std::byte> write_re3_mdf2_parameter(Bytes mdf, std::uint32_t mdf_suffix,
    std::string_view material, std::string_view property, std::uint32_t component, float value)
{
    return write_legacy_mdf2_parameter(mdf, mdf_suffix, StaticProfile::Re3Legacy,
                                       material, property, component, value);
}

std::vector<StaticMaterial> read_mdf2_materials(Bytes bytes, std::uint32_t suffix, resource::Mdf2Profile profile)
{
    const auto& route = material_route(suffix, profile);
    require(!route.inspection_only(), "This MDF2 profile requires layout inspection.");
    if (profile == resource::Mdf2Profile::Re3Legacy)
        return read_legacy_materials(bytes, StaticProfile::Re3Legacy);
    return read_materials(bytes, suffix, route.game);
}

Mdf2Inspection inspect_mdf2(Bytes bytes, std::uint32_t suffix, resource::Mdf2Profile profile)
{
    Mdf2Inspection result;
    result.profile = profile;
    const auto& route = material_route(suffix, profile);
    result.materials = read_materials(bytes, suffix, route.game, {.inspection = &result});
    if (route.packed()) mdf2_detail::inspect_reasy(bytes, result);
    return result;
}

std::vector<StaticMaterial> read_re2_rt_materials(Bytes bytes)
{
    return read_mdf2_materials(bytes, 21, resource::Mdf2Profile::Re2Rt);
}

std::vector<StaticMaterial> read_re3_rt_materials(Bytes bytes, std::span<const std::string> mesh_slots)
{
    auto rows = read_mdf2_materials(bytes, 21, resource::Mdf2Profile::Re3Rt);
    if (mesh_slots.empty()) return rows;
    return in_mesh_order(std::move(rows), mesh_slots);
}

namespace
{
void bind_materials(Re2StaticModel& model, Bytes mesh, Bytes mdf, std::uint8_t count,
                    std::uint64_t remap, std::uint64_t names, std::uint64_t buffer,
                    const StaticLayout& layout)
{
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
    std::vector<std::string> slots;
    while (!table.eof())
    {
        const auto index = table.read_u16();
        require(index < count, "Invalid mesh material name index.");
        slots.push_back(labels[index]);
    }
    model.materials = in_mesh_order(read_materials(mdf, layout.mdf, layout.game), slots);
}

void read_vertices(Re2StaticModel& model, Bytes mesh, const Geometry& g,
                   std::uint32_t vertices, Position minimum, Position maximum)
{
    const unsigned planes = model.has_uv1 ? 4 : 3;
    auto streams = section(mesh, g.elements, planes * 8);
    constexpr std::array<unsigned, 4> strides{12, 8, 4, 4};
    std::uint64_t extent = 0;
    for (unsigned i = 0; i < planes; ++i)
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

    // The planes span the entire mesh, including all groups and draws.
    model.attributes.resize(vertices);
    for (auto& vertex : model.attributes)
    {
        vertex.normal = direction(reader, vertex.packed_normal);
        vertex.tangent = direction(reader, vertex.packed_tangent);
    }
    for (auto& vertex : model.attributes)
        vertex.uv0 = {uv_component(reader), uv_component(reader)};
    if (model.has_uv1)
        for (auto& vertex : model.attributes)
            vertex.uv1 = {uv_component(reader), uv_component(reader)};
}

} // namespace

Re2StaticModel read_legacy_static_model(Bytes mesh, Bytes mdf, StaticProfile profile)
{
    const auto& entry = static_layout(profile);
    require(mesh.size() <= 128u * 1024 * 1024 && mdf.size() <= 16u * 1024 * 1024,
            "Static model exceeds inspection budget.");
    (void)resource::read_legacy_render_header("mesh", entry.mesh, mesh, mesh.size());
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
    const auto uv_sets = data.read_u8();
    require(slots && names == slots && (uv_sets == 1 || uv_sets == 2) && data.read_u8() == 1,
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
    model.has_uv1 = uv_sets == 2;
    bind_materials(model, mesh, mdf, slots, remap, strings, buffer, entry);
    const auto geometry = buffers(mesh, buffer, 2u + uv_sets);
    DrawReader reader{section(mesh, geometry.indices, geometry.index_bytes), 0,
                      geometry.vertex_bytes / (20u + 4u * uv_sets), slots};
    reader.read(mesh, lod, remap, model.draws, model.indices);
    require(reader.indices.eof() && model.draws.size() == draws, "Unaccounted draw or index data.");
    read_vertices(model, mesh, geometry, reader.vertices, minimum, maximum);
    return model;
}

std::vector<std::byte> write_dmc5_static_indices(
    Bytes mesh, std::uint32_t mesh_suffix, Bytes mdf, std::uint32_t mdf_suffix,
    std::span<const std::uint16_t> indices)
{
    const auto profile = static_profile(mesh_suffix, mdf_suffix);
    require(profile == StaticProfile::Dmc5Legacy, "Index editing requires the DMC5 pair.");
    std::vector<std::byte> result;
    {
        const auto model = read_legacy_static_model(mesh, mdf, profile);
        require(indices.size() == model.indices.size(), "Index count must stay fixed.");
        const auto offset = section(mesh, 80, 8).read_u64();
        const auto geometry = buffers(mesh, offset, model.has_uv1 ? 4u : 3u);
        result.assign(mesh.begin(), mesh.end());
        core::BinaryWriter writer(std::span<std::byte>(result).subspan(
            static_cast<std::size_t>(geometry.indices), geometry.index_bytes));
        for (const auto& draw : model.draws)
        {
            for (const auto index : indices.subspan(draw.first_index, draw.index_count))
            {
                require(index < draw.vertex_count, "Replacement index outside draw.");
                writer.write_u16(index);
            }
            if (draw.index_count % 2) writer.skip(2);
        }
        require(writer.eof(), "Incomplete index rewrite.");
    }
    const auto check = read_legacy_static_model(result, mdf, profile);
    require(std::ranges::equal(check.indices, indices), "Index verification failed.");
    return result;
}

std::vector<StaticMaterial> read_re2_materials(Bytes mdf)
{
    return read_legacy_materials(mdf, StaticProfile::Re2Legacy);
}

Re2StaticModel read_re2_static_model(Bytes mesh, Bytes mdf)
{
    return read_legacy_static_model(mesh, mdf, StaticProfile::Re2Legacy);
}
} // namespace reclone::render
