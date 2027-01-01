#pragma once

#include "reclone/render/re2_static_model.hpp"
#include "reclone/resource/mdf2_profile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reclone::render
{
// Offsets are absolute file bytes except relative_offset, measured from
// the row's value block. Preserve both stored hashes in physical order.
struct Mdf2TextureRecord
{
    std::uint64_t offset, name_offset, path_offset;
    std::array<std::uint32_t, 2> hashes;
    std::string name, path;
    std::int32_t locked{}; // Raw REasy field at +24.
};

struct Mdf2PropertyRecord
{
    std::uint64_t offset, name_offset;
    std::array<std::uint32_t, 2> hashes;
    std::uint32_t relative_offset;
    std::string name;
    std::uint16_t component_locked{}; // Raw bits at +22 for REasy .13 and later.
};

// Physical GPBF pair. The two words following the path are opaque.
struct Mdf2GpbfRecord
{
    std::uint64_t offset, name_offset, path_offset;
    std::array<std::uint32_t, 2> hashes, words;
    std::string name, path;
};

// One entry in a REasy shader LOD directory. Each absolute pointer
// addresses the length word of a list of indices local to this material.
struct Mdf2LodRedirect
{
    std::uint64_t offset, texture_indices_offset, gpbf_indices_offset;
    std::vector<std::int32_t> texture_indices, gpbf_indices;
};

// The shader and first flag word remain in StaticMaterial. The original
// SF6 layout also occurs in the later packed rows.
struct Mdf2Sf6Fields
{
    std::uint32_t bake_count, flags_b, shader_lods;
    std::uint64_t lod_redirect;
    std::vector<Mdf2LodRedirect> lod_redirects;
};
using Mdf2ShaderFields = Mdf2Sf6Fields;

struct Mdf2MaterialRecord
{
    std::uint64_t offset, name_offset, master_offset;
    std::uint64_t texture_table, property_table, gpbf_offset, value_offset;
    std::uint32_t value_size;
    std::string master_path;
    std::vector<Mdf2TextureRecord> textures;
    std::vector<Mdf2PropertyRecord> properties;
    std::array<std::uint32_t, 2> gpbf_counts{}; // Name count, data count.
    std::vector<Mdf2GpbfRecord> gpbf;
    std::optional<Mdf2ShaderFields> sf6{}; // Original public member, present from .31.
    std::optional<std::uint64_t> re7_unknown{}; // .6, +12.
    std::optional<std::uint32_t> parameter_value_count{}; // Onimusha .51, +20.
    std::optional<std::uint64_t> flags2{}; // Standard .51, +48.

    [[nodiscard]] const std::optional<Mdf2ShaderFields>& shader_fields() const noexcept { return sf6; }
};

// Each record describes materials[i] in file order. A descriptor's exact
// name selects its resource key or binary32 values in that material.
// Inspection-only profiles use normalized unversioned keys and list the
// possible physical keys separately. A suffix cannot select a title update.
struct Mdf2Inspection
{
    std::uint32_t suffix{};
    std::uint16_t revision{};
    std::size_t size{};
    std::vector<StaticMaterial> materials;
    std::vector<Mdf2MaterialRecord> rows;
    std::map<std::string, std::vector<std::string>> key_candidates;
    resource::Mdf2Profile profile{};
};

// The caller supplies the physical suffix and the independently selected
// profile. Semantic reads support RE2 legacy, DMC5 and RE3 legacy
// (64-byte rows) and the revision 1 profiles with 80-byte rows and empty GPBF.
[[nodiscard]] std::vector<StaticMaterial> read_mdf2_materials(
    std::span<const std::byte> file, std::uint32_t suffix, resource::Mdf2Profile profile);
// Legacy static inspection preserves shared property spans without granting
// write access to them. The .10 profiles store the count before a full 32-bit
// relative offset. Inspection accepts at most one GPBF pair per 80-byte row.
// Explicit .31+ profiles use alternating pairs in aligned or packed tables.
[[nodiscard]] Mdf2Inspection inspect_mdf2(
    std::span<const std::byte> file, std::uint32_t suffix, resource::Mdf2Profile profile);
} // namespace reclone::render
