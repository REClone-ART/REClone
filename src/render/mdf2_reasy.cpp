#include "mdf2_reasy.hpp"
#include "mesh_streams.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace reclone::render::mdf2_detail
{
namespace
{
using namespace mesh_detail;

// REasy emits one copy for every pointer site in file order. Even when
// the pointer aliases the first occurrence, its later copy occupies space.
void check_strings(Bytes before_values, const Mdf2Inspection& file)
{
    // The last GPBF row can alias an earlier empty table from .40.
    // The first physical string is always the first material name.
    auto cursor = file.rows.front().name_offset;
    std::map<std::string_view, std::uint64_t> first;
    const auto visit = [&](std::uint64_t pointer, std::string_view text) {
        const auto origin = first.try_emplace(text, cursor).first->second;
        require(pointer == origin, "Invalid REasy string order or alias.");
        const auto size = 2 * (text.size() + 1);
        auto copy = section(before_values, cursor, size);
        if (pointer != cursor)
            require(std::ranges::equal(copy.read_bytes(size), section(before_values, pointer, size).read_bytes(size)),
                    "Mismatched REasy duplicate string.");
        cursor += size;
    };
    for (const auto& material : file.materials)
    {
        const auto& row = file.rows[material.mdf_index];
        visit(row.name_offset, material.name);
        visit(row.master_offset, row.master_path);
    }
    for (const auto& row : file.rows)
        for (const auto& t : row.textures)
        {
            visit(t.name_offset, t.name);
            visit(t.path_offset, t.path);
        }
    for (const auto& row : file.rows)
        for (const auto& p : row.properties) visit(p.name_offset, p.name);
    for (const auto& row : file.rows)
    {
        std::set<std::string_view> names;
        for (const auto& pair : row.gpbf)
        {
            require(names.insert(pair.name).second, "Duplicate REasy GPBF name.");
            visit(pair.name_offset, pair.name);
            visit(pair.path_offset, pair.path);
        }
    }
    require(cursor == before_values.size(), "Unexpected REasy string pool extent.");
}

void check_values(Bytes bytes, const Mdf2MaterialRecord& row, const StaticMaterial& material)
{
    auto values = section(bytes, row.value_offset, row.value_size);
    const auto padding = [&](std::size_t end) {
        require(end >= values.position(), "Unordered REasy properties.");
        const auto gap = values.read_bytes(end - values.position());
        require(std::ranges::all_of(gap, [](std::byte b) { return b == std::byte{}; }),
                "Nonzero REasy value padding.");
    };
    for (const auto& p : row.properties)
    {
        padding(p.relative_offset);
        values.skip(4 * material.parameters.at(p.name).size());
    }
    if (row.parameter_value_count)
    {
        // Onimusha .51 reserves float slots including holes. The storage
        // must cover that reservation rounded up to a 16-byte boundary.
        const auto reserved = std::uint64_t{*row.parameter_value_count} * 4;
        require(values.position() <= reserved && (reserved + 15) / 16 * 16 <= row.value_size,
                "Invalid Onimusha MDF2 parameter value count.");
    }
    padding(row.value_size);
}

// The descriptor layout interprets each list as an ordered subset of
// the current material's texture or GPBF slots. Never seek to a file
// pointer until it agrees with the next physical position.
std::vector<std::int32_t> indices(BinaryReader& tail, std::uint64_t expected,
                                  std::size_t slots, std::size_t& budget)
{
    require(expected == tail.position() && tail.remaining() >= 4, "Invalid REasy LOD list pointer.");
    const auto count = tail.read_i32();
    require(count >= 0, "Negative REasy LOD list length.");
    const auto n = static_cast<std::size_t>(count);
    require(n <= slots && n <= budget && n <= tail.remaining() / 4, "Invalid REasy LOD list extent.");
    if (!n) return {};
    budget -= n;
    std::vector<std::int32_t> result;
    result.reserve(n);
    std::vector<bool> used(slots);
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto value = tail.read_i32();
        const auto slot = static_cast<std::size_t>(value);
        require(value >= 0 && slot < slots && !used[slot], "Invalid or repeated REasy LOD index.");
        used[slot] = true;
        result.push_back(value);
    }
    return result;
}
} // namespace

void inspect_reasy(std::span<const std::byte> bytes, Mdf2Inspection& file)
{
    check_strings(bytes.first(static_cast<std::size_t>(file.rows.front().value_offset)), file);
    const auto& last = file.rows.back();
    core::BinaryReader tail(bytes);
    tail.seek(static_cast<std::size_t>(last.value_offset + last.value_size));
    std::size_t budget = 65536; // Aggregate serialized indices, independent of the descriptor limit.
    for (const auto& material : file.materials)
    {
        auto& row = file.rows[material.mdf_index];
        check_values(bytes, row, material);
        if (!row.sf6) continue;
        auto& sf6 = *row.sf6;
        if (!sf6.shader_lods)
        {
            require(!sf6.lod_redirect, "Unexpected REasy LOD pointer for an empty directory.");
            continue;
        }
        // Each level has two absolute offsets and at least two length words.
        require(sf6.lod_redirect == tail.position() && sf6.shader_lods <= tail.remaining() / 24,
                "Invalid REasy LOD directory extent or order.");
        core::BinaryReader table(tail.read_bytes(16 * sf6.shader_lods));
        sf6.lod_redirects.reserve(sf6.shader_lods);
        while (!table.eof())
        {
            Mdf2LodRedirect lod{sf6.lod_redirect + table.position(), table.read_u64(), table.read_u64(), {}, {}};
            lod.texture_indices = indices(tail, lod.texture_indices_offset, row.textures.size(), budget);
            lod.gpbf_indices = indices(tail, lod.gpbf_indices_offset, row.gpbf.size(), budget);
            sf6.lod_redirects.push_back(std::move(lod));
        }
    }
    require(tail.eof(), "Unexpected data after REasy LOD directories.");
}
} // namespace reclone::render::mdf2_detail
