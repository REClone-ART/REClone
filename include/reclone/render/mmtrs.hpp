#pragma once

#include "reclone/resource/mdf2_profile.hpp"
#include "reclone/resource/sf6_mmtr.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::render
{
struct Mdf2Inspection;

struct MmtrsMember
{
    // Absolute byte positions of the pointer, its target and this level's
    // own physical copy. A repeated path can have two different positions.
    std::size_t pointer_offset, path_offset, copy_offset;
    std::string path, key;
    std::vector<std::string> candidates;
};

struct MmtrsFamily
{
    std::uint32_t suffix;
    std::size_t size;
    std::vector<MmtrsMember> members; // Index is the shader LOD.
};

// SF6 REasy only. The caller supplies the external version, which the
// eight-byte count and reserved-word header does not encode.
[[nodiscard]] MmtrsFamily inspect_mmtrs(std::span<const std::byte> file,
                                        std::uint32_t suffix, resource::Mdf2Profile profile);

// Check a single material against the full, versioned STM family key.
// Does not resolve, open or execute any member.
void validate_mmtrs_material(const MmtrsFamily& family, std::string_view family_key,
                             const Mdf2Inspection& file, std::size_t row);

enum class Sf6Match { Unobserved, Ambiguous, Exact, CaseFolded };

struct Sf6Descriptor
{
    bool gpu_buffer;
    std::size_t index, byte_offset;
    std::string name;
    Sf6Match match{};
    std::string declared_name;
    std::optional<std::uint8_t> type;
};

struct Sf6Parameter
{
    std::string name;
    std::uint32_t byte_offset, byte_size;
    Sf6Match match{};
    std::string declared_name;
};

// Byte offsets are relative to the material allocation, never MMTR file
// offsets. Named SRVs provide declaration evidence only.
struct Sf6Comparison
{
    std::size_t allocation_size{};
    std::optional<std::size_t> baked_offset;
    std::vector<Sf6Descriptor> descriptors;
    std::vector<Sf6Parameter> parameters;
    std::vector<Sf6Parameter> extra_parameters;
    // Folded MDF texture names, including those omitted by a redirect.
    std::map<std::string, std::uint8_t> texture_name_srv_types;
    bool user_material{};
    bool parameter_size_checked{};
};

// Check the selected packed SF6 row before resolving its MMTR candidates.
// A direct master has no MMTRS family or shader LOD directory.
void validate_sf6_direct_material(const Mdf2Inspection& file, std::size_t row);

// Compare all texture and GPBF slots in file order with one exact MMTR key.
[[nodiscard]] Sf6Comparison compare_sf6_direct(
    const Mdf2Inspection& file, std::size_t row, const resource::Sf6MasterMaterial& member,
    std::string_view member_key);

// Compare the redirected slots for one exact physical key at one family level.
[[nodiscard]] Sf6Comparison compare_sf6_member(
    const MmtrsFamily& family, std::string_view family_key, const Mdf2Inspection& file,
    std::size_t row, std::size_t level, const resource::Sf6MasterMaterial& member,
    std::string_view member_key);
} // namespace reclone::render
