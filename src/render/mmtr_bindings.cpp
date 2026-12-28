#include "reclone/render/mmtrs.hpp"
#include "reclone/render/mdf2.hpp"
#include "material_keys.hpp"
#include "mesh_streams.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <utility>

namespace reclone::render
{
namespace
{
using mesh_detail::require;
using View = std::string_view;

std::string folded(View name)
{
    std::string key(name);
    for (auto& ch : key)
        if ('A' <= ch && ch <= 'Z') ch = static_cast<char>(ch + ('a' - 'A'));
    return key;
}

bool reserved(View name)
{
    const auto key = folded(name);
    return key.starts_with("capcom_material_reserve") || key.starts_with("var_capcom_material_reserve");
}

// Each namespace is case sensitive. A fallback is useful only when it is
// unique on BOTH sides, including slots omitted from the active level.
struct Names
{
    std::map<std::string, View> unique;

    void add(View name)
    {
        const auto [it, fresh] = unique.try_emplace(folded(name), name);
        if (!fresh && it->second != name) it->second = {};
    }

    View resolve(View name, const Names& other, Sf6Match& match) const
    {
        const auto key = folded(name);
        const auto found = other.unique.find(key);
        if (found == other.unique.end()) return {};
        if (found->second.empty() || unique.at(key).empty())
        {
            match = Sf6Match::Ambiguous;
            return {};
        }
        match = Sf6Match::CaseFolded;
        return found->second;
    }
};

struct Resources
{
    Names slots, declarations;
    std::map<View, std::set<std::uint8_t>> types;

    void add(const resource::Sf6Declaration& d)
    {
        declarations.add(d.name);
        types[d.name].insert(d.type);
    }

    void compare(Sf6Descriptor& slot) const
    {
        View name = slot.name;
        if (types.contains(name)) slot.match = Sf6Match::Exact;
        else name = slots.resolve(name, declarations, slot.match);
        if (name.empty()) return;
        const auto& kinds = types.at(name);
        require(kinds.size() == 1, "Conflicting MMTR resource types for an MDF2 slot.");
        slot.declared_name = name;
        slot.type = *kinds.begin();
    }
};

struct Parameters
{
    using Span = std::pair<std::uint32_t, std::uint32_t>;
    Names slots;
    std::map<View, Span> fields;
    std::map<std::uint32_t, std::uint32_t> occupied;

    void add(const resource::Sf6Variable& field)
    {
        if (reserved(field.name)) return;
        const Span range{field.byte_offset, field.byte_size};
        const auto [it, fresh] = fields.try_emplace(field.name, range);
        require(fresh || it->second == range, "Conflicting UserMaterial variable ranges.");
    }

    void claim(std::uint32_t offset, std::uint32_t size)
    {
        const auto next = occupied.lower_bound(offset);
        require((next == occupied.end() || next->first >= offset + size) &&
                (next == occupied.begin() || std::prev(next)->second <= offset),
                "Overlapping MDF2 and MMTR parameter declarations.");
        occupied.emplace_hint(next, offset, offset + size);
    }

    void compare(Sf6Comparison& result)
    {
        std::map<View, Sf6Parameter*> supplied;
        for (auto& p : result.parameters)
        {
            claim(p.byte_offset, p.byte_size);
            supplied.emplace(p.name, &p);
        }
        // Check every spelling against the MDF, even when another program
        // already provided an exact match for that parameter.
        for (const auto& [name, span] : fields)
        {
            auto it = supplied.find(name);
            const bool exact = it != supplied.end();
            if (!exact)
            {
                const auto f = slots.unique.find(folded(name));
                if (f != slots.unique.end() && !f->second.empty()) it = supplied.find(f->second);
            }
            if (it == supplied.end())
            {
                claim(span.first, span.second);
                result.extra_parameters.push_back({std::string(name), span.first, span.second, {}, {}});
                continue;
            }
            auto& p = *it->second;
            require(span == Span{p.byte_offset, p.byte_size},
                    "MDF2 and MMTR parameter offset or width differs.");
            if (exact || p.match == Sf6Match::Unobserved)
            {
                p.match = exact ? Sf6Match::Exact : Sf6Match::CaseFolded;
                p.declared_name = name;
            }
            else if (p.match != Sf6Match::Exact)
            {
                p.match = Sf6Match::Ambiguous;
                p.declared_name.clear();
            }
        }
    }
};

std::size_t aligned(std::size_t bytes)
{
    return (bytes + 15) / 16 * 16;
}
} // namespace

Sf6Comparison compare_sf6_member(const MmtrsFamily& family, View family_key,
                                 const Mdf2Inspection& file, std::size_t row, std::size_t level,
                                 const resource::Sf6MasterMaterial& member, View member_key)
{
    validate_mmtrs_material(family, family_key, file, row);
    require(level < family.members.size() && resource::sf6_mmtr_version(member.suffix),
            "Invalid SF6 member level or revision.");
    require(resource::normalize_path(member_key) ==
                mdf2_detail::versioned_key(family.members[level].key, member.suffix),
            "MMTR resource does not match the selected family level.");
    const auto& layout = file.rows[row];
    const auto& material = file.materials[row];
    const auto& fields = *layout.shader_fields();
    const auto& lod = fields.lod_redirects[level];
    Resources textures, buffers;
    Parameters parameters;
    Sf6Comparison result;
    for (const auto& t : layout.textures) textures.slots.add(t.name);
    for (const auto& b : layout.gpbf) buffers.slots.add(b.name);
    for (const auto& p : layout.properties)
    {
        if (reserved(p.name)) continue;
        parameters.slots.add(p.name);
        const auto count = material.parameters.at(p.name).size();
        require(count && count <= 4 && p.relative_offset % 4 == 0 && p.relative_offset <= layout.value_size &&
                count * 4 <= layout.value_size - p.relative_offset, "Invalid MDF2 parameter span.");
        result.parameters.push_back({p.name, p.relative_offset, static_cast<std::uint32_t>(4 * count), {}, {}});
    }
    for (const auto& target : member.targets)
        for (const auto& program : target)
            for (const auto& d : program.declarations)
            {
                if (d.kind == resource::Sf6ResourceKind::ConstantBuffer && folded(d.name) == "usermaterial")
                {
                    if (d.name == "UserMaterial")
                    {
                        require(d.byte_size == layout.value_size, "UserMaterial and MDF2 buffer sizes differ.");
                        result.parameter_size_checked = true;
                    }
                    result.user_material = true;
                    for (const auto& field : d.variables) parameters.add(field);
                }
                if (d.kind != resource::Sf6ResourceKind::ShaderResource || d.name.empty()) continue;
                const auto key = folded(d.name);
                if (textures.slots.unique.contains(key))
                    require(result.texture_name_srv_types.try_emplace(key, d.type).first->second == d.type,
                            "Conflicting MMTR resource types for an MDF2 texture name.");
                if (d.type >= 1 && d.type <= 6) textures.add(d);
                if (d.type == 0x80) buffers.add(d);
            }
    parameters.compare(result);

    auto cursor = aligned(layout.value_size);
    const auto append = [&](const auto& indices, const auto& slots, const Resources& resources, bool gpu) {
        for (auto index : indices)
        {
            const auto i = static_cast<std::size_t>(index);
            require(i < slots.size(), "Invalid SF6 descriptor index.");
            result.descriptors.push_back({gpu, i, cursor, slots[i].name, {}, {}, {}});
            resources.compare(result.descriptors.back());
            cursor += 4;
        }
    };
    append(lod.texture_indices, layout.textures, textures, false);
    append(lod.gpbf_indices, layout.gpbf, buffers, true);
    if (fields.bake_count)
    {
        result.baked_offset = cursor;
        cursor += 4; // One word regardless of the baked array length.
    }
    result.allocation_size = aligned(cursor);
    return result;
}
} // namespace reclone::render
