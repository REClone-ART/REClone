#include "reclone/render/mmtrs.hpp"
#include "reclone/render/mdf2.hpp"
#include "material_keys.hpp"
#include "mesh_streams.hpp"

#include <iterator>
#include <limits>
#include <map>
#include <ranges>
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
        require(size && size <= std::numeric_limits<std::uint32_t>::max() - offset,
                "Invalid SF6 parameter extent.");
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

std::size_t add_bytes(std::size_t bytes, std::size_t count)
{
    require(count <= std::numeric_limits<std::size_t>::max() - bytes, "SF6 material allocation overflow.");
    return bytes + count;
}

std::size_t aligned(std::size_t bytes)
{
    return add_bytes(bytes, 15) / 16 * 16;
}

Sf6Comparison compare_declarations(const Mdf2Inspection& file, std::size_t row,
                                   const resource::Sf6MasterMaterial& member, const Mdf2LodRedirect* redirect)
{
    const auto& layout = file.rows[row];
    const auto& material = file.materials[row];
    const auto& fields = *layout.shader_fields();
    require(layout.value_size % 4 == 0, "Invalid SF6 parameter allocation.");
    Resources textures, buffers;
    Parameters parameters;
    Sf6Comparison result;
    for (const auto& t : layout.textures) textures.slots.add(t.name);
    for (const auto& b : layout.gpbf) buffers.slots.add(b.name);
    for (const auto& p : layout.properties)
    {
        if (reserved(p.name)) continue;
        parameters.slots.add(p.name);
        const auto parameter = material.parameters.find(p.name);
        require(parameter != material.parameters.end(), "Missing MDF2 parameter values.");
        const auto count = parameter->second.size();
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

    // Only a redirected level pads the parameter block before its words.
    // A direct master uses both complete directories in file order.
    auto cursor = redirect ? aligned(layout.value_size) : layout.value_size;
    const auto append = [&](const auto& indices, const auto& slots, const Resources& resources, bool gpu) {
        for (auto index : indices)
        {
            const auto i = static_cast<std::size_t>(index);
            require(i < slots.size(), "Invalid SF6 descriptor index.");
            result.descriptors.push_back({gpu, i, cursor, slots[i].name, {}, {}, {}});
            resources.compare(result.descriptors.back());
            cursor = add_bytes(cursor, 4);
        }
    };
    if (redirect)
    {
        append(redirect->texture_indices, layout.textures, textures, false);
        append(redirect->gpbf_indices, layout.gpbf, buffers, true);
    }
    else
    {
        append(std::views::iota(std::size_t{0}, layout.textures.size()), layout.textures, textures, false);
        append(std::views::iota(std::size_t{0}, layout.gpbf.size()), layout.gpbf, buffers, true);
    }
    if (fields.bake_count)
    {
        result.baked_offset = cursor;
        cursor = add_bytes(cursor, 4); // One word regardless of the baked array length.
    }
    result.allocation_size = aligned(cursor);
    return result;
}
} // namespace

void validate_sf6_direct_material(const Mdf2Inspection& file, std::size_t row)
{
    require(file.profile == resource::Mdf2Profile::Sf6Reasy && file.suffix == 31 && file.revision == 1,
            "Expected an SF6 REasy MDF2.31 material.");
    require(row < file.rows.size() && row < file.materials.size() && file.materials[row].mdf_index == row,
            "Invalid SF6 material index.");
    const auto& master = file.materials[row].master;
    const auto& layout = file.rows[row];
    require(master.ends_with(".mmtr") && !master.ends_with("/.mmtr") &&
            resource::normalize_path(layout.master_path) == master,
            "Expected a direct SF6 MMTR reference.");
    const auto& fields = layout.shader_fields();
    require(fields && !fields->shader_lods && !fields->lod_redirect && fields->lod_redirects.empty(),
            "A direct SF6 master cannot use shader LOD redirects.");
}

Sf6Comparison compare_sf6_direct(const Mdf2Inspection& file, std::size_t row,
                                 const resource::Sf6MasterMaterial& member, View member_key)
{
    validate_sf6_direct_material(file, row);
    require(resource::sf6_mmtr_version(member.suffix) &&
            resource::normalize_path(member_key) ==
                mdf2_detail::versioned_key(file.materials[row].master, member.suffix),
            "MMTR resource does not match the selected direct material.");
    return compare_declarations(file, row, member, nullptr);
}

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
    return compare_declarations(file, row, member, &file.rows[row].shader_fields()->lod_redirects[level]);
}
} // namespace reclone::render
