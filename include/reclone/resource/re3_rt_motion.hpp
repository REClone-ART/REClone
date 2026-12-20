#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reclone::resource
{
struct RtMotionBone
{
    std::string name;
    std::int32_t parent;
    std::uint32_t hash;
};

struct RtBoneClip
{
    std::uint16_t joint;
    std::uint8_t channels;
    std::uint32_t hash;
};

struct RtMotion
{
    std::uint64_t offset;
    std::string name;
    float frames;
    std::uint16_t fps, bone_count;
    std::size_t track_count = 0;
    std::vector<RtMotionBone> bones; // Empty if the embedded skeleton is external.
    std::vector<RtBoneClip> clips;
};

struct RtMotionSlot
{
    enum class Kind { empty, motion, tree };
    Kind kind;
    std::uint16_t number;
    std::uint64_t offset;
    std::optional<std::size_t> motion_index;
};

struct RtMotionDirectory
{
    std::string list_name, base_list_path;
    std::vector<RtMotionSlot> slots; // File order, including empty and aliased slots.
    std::vector<RtMotion> motions;   // One per distinct MOT offset, in file offset order.
};

// Standalone MOT.492 or MOTLIST.524. No external resolution or keyframe sampling.
[[nodiscard]] RtMotionDirectory read_re3_rt_motion_directory(std::span<const std::byte> file);
} // namespace reclone::resource
