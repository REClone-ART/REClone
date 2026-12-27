#include "reclone/render/mmtrs.hpp"
#include "reclone/render/mdf2.hpp"
#include "material_keys.hpp"
#include "mesh_streams.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace reclone::render
{
namespace
{
using namespace mesh_detail;

bool supported(std::uint32_t suffix)
{
    return suffix == 221102761 || suffix == 250109895;
}

std::string member_key(const std::string& path)
{
    // normalize_path folds duplicate separators. Reject empty serialized
    // segments before that normalization loses information.
    const auto separator = [](char c) { return c == '/' || c == '\\'; };
    for (std::size_t i = 1; i < path.size(); ++i)
        require(!separator(path[i]) || !separator(path[i - 1]), "Empty MMTRS path segment.");
    auto key = resource::normalize_path(path);
    require(key.ends_with(".mmtr") && !key.ends_with("/.mmtr"), "Expected an unversioned MMTR member.");
    return key;
}
} // namespace

MmtrsFamily inspect_mmtrs(std::span<const std::byte> file, std::uint32_t suffix,
                           resource::Mdf2Profile profile)
{
    require(profile == resource::Mdf2Profile::Sf6Reasy && supported(suffix),
            "Unsupported MMTRS profile or revision.");
    require(file.size() >= 8 && file.size() <= (16u << 20), "Invalid MMTRS size.");
    core::BinaryReader table(file);
    const auto count = table.read_u32();
    require(table.read_u32() == 0 && count && count <= 8192 && count <= table.remaining() / 8,
            "Invalid MMTRS count, table or reserved word.");

    // Walk the pool in physical order. Never follow an unverified offset.
    // The writer interns exact spellings but still emits every copy.
    std::size_t cursor = 8 + 8 * count;
    MmtrsFamily family{suffix, file.size(), {}};
    family.members.reserve(count);
    std::map<std::string_view, std::size_t> first;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto pointer_offset = table.position();
        const auto pointer = table.read_u64();
        auto path = label(file, cursor, true);
        auto key = member_key(path);
        auto candidates = mdf2_detail::sf6_candidates(key, "mmtr");
        family.members.push_back({pointer_offset, 0, cursor, std::move(path), std::move(key),
                                  std::move(candidates)});
        // reserve(count) keeps the stored strings stable for the views.
        auto& member = family.members.back();
        member.path_offset = first.try_emplace(member.path, cursor).first->second;
        require(pointer == member.path_offset, "Invalid MMTRS path order or duplicate pointer.");
        cursor += (member.path.size() + 1) * 2;
    }
    require(cursor == file.size(), "Unexpected data after the MMTRS string pool.");
    return family;
}

void validate_mmtrs_material(const MmtrsFamily& family, std::string_view family_key,
                             const Mdf2Inspection& file, std::size_t row)
{
    require(file.profile == resource::Mdf2Profile::Sf6Reasy && file.suffix == 31 &&
            file.revision == 1 && supported(family.suffix), "Expected an SF6 REasy material and family.");
    require(row < file.rows.size() && row < file.materials.size() && file.materials[row].mdf_index == row,
            "Invalid MMTRS material index.");
    const auto& master = file.materials[row].master;
    require(master.ends_with(".mmtrs") && !master.ends_with("/.mmtrs") &&
            resource::normalize_path(family_key) == mdf2_detail::versioned_key(master, family.suffix),
            "Selected material does not reference this MMTRS family.");
    const auto& fields = file.rows[row].sf6;
    require(fields && !family.members.empty() && fields->shader_lods == family.members.size() &&
            fields->lod_redirects.size() == family.members.size(), "MMTRS and material LOD counts differ.");
}
} // namespace reclone::render
