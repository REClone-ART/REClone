#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reclone::resource
{
// These readers stop at the indicated directories. They do not execute content.
struct EffectDirectory
{
    std::vector<std::string> entries, actions, field_names, field_textures;
    std::uint32_t bone_count;
    std::size_t payload_offset;
};

struct MasterMaterialDirectory
{
    std::uint16_t targets;
    std::vector<std::string> programs;
    std::size_t data_offset;
};

struct JointDirectory
{
    std::uint16_t inputs, outputs;
    std::size_t cone_drivers, joint_drivers;
    std::vector<std::string> joints;
};

struct MotionInfo
{
    std::string name;
    float frames;
    std::uint16_t frame_rate, bones, clips;
    std::size_t source_offset = 0;
    std::size_t tracks;
    std::vector<std::int16_t> bone_parents;
    std::vector<std::string> bone_names; // Only populated for standalone MOT.78.
};

struct MotionBankFields
{
    std::int32_t bank_id;
    std::uint32_t bank_type;
    std::uint64_t bank_type_mask_bits;
};

struct MotionDirectory
{
    std::vector<std::string> list_paths;
    std::vector<MotionInfo> motions;
    std::size_t tree_slots = 0, empty_slots = 0;
    // MOTBANK.3 only. Each record corresponds to list_paths at the same index.
    std::vector<MotionBankFields> bank_fields;
    std::optional<std::string> uvar_path, jmap_path;
};

using AssetBytes = std::span<const std::byte>;
[[nodiscard]] EffectDirectory read_effect_directory(AssetBytes file, std::uint32_t version);
[[nodiscard]] MasterMaterialDirectory read_master_material_directory(AssetBytes file);
[[nodiscard]] JointDirectory read_re2_joint_directory(AssetBytes file);
[[nodiscard]] MotionDirectory read_re3_motion_directory(AssetBytes file);
} // namespace reclone::resource
