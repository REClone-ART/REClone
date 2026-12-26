#pragma once

#include "reclone/render/re2_static_model.hpp"
#include "reclone/resource/mdf2_profile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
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
};

struct Mdf2PropertyRecord
{
    std::uint64_t offset, name_offset;
    std::array<std::uint32_t, 2> hashes;
    std::uint32_t relative_offset;
    std::string name;
};

// Physical GPBF pair. The two words following the path are opaque.
struct Mdf2GpbfRecord
{
    std::uint64_t offset, name_offset, path_offset;
    std::array<std::uint32_t, 2> hashes, words;
    std::string name, path;
};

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
};

// Each record describes materials[i] in file order. A descriptor's exact
// name selects its resolved key or binary32 values in that material.
struct Mdf2Inspection
{
    std::uint32_t suffix{};
    std::uint16_t revision{};
    std::size_t size{};
    std::vector<StaticMaterial> materials;
    std::vector<Mdf2MaterialRecord> rows;
};

// The caller supplies the physical suffix and the independently selected
// profile. Semantic reads require revision 1 and empty GPBF directories.
[[nodiscard]] std::vector<StaticMaterial> read_mdf2_materials(
    std::span<const std::byte> file, std::uint32_t suffix, resource::Mdf2Profile profile);
// Inspection also accepts one packed GPBF pair per material. Multiple
// pairs in a single row have conflicting physical ordering conventions.
[[nodiscard]] Mdf2Inspection inspect_mdf2(
    std::span<const std::byte> file, std::uint32_t suffix, resource::Mdf2Profile profile);
} // namespace reclone::render
