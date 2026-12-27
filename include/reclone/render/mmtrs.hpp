#pragma once

#include "reclone/resource/mdf2_profile.hpp"

#include <cstddef>
#include <cstdint>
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
} // namespace reclone::render
