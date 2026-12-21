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
    std::uint32_t track_offset; // Motion-relative, one 20-byte row per set channel bit.
    std::uint8_t weight;
};

struct RtSequence
{
    std::uint64_t clip_offset; // CLIP.43, relative to the containing motion.
    std::vector<std::int32_t> track_ids; // Preserve -1 without assigning it a meaning.
};

enum class RtSkeletonStatus
{
    local, shared, missing_owner, ambiguous_owner, invalid_hierarchy,
    duplicate_hash, count_mismatch, hash_mismatch
};

[[nodiscard]] const char* skeleton_status_name(RtSkeletonStatus status);

struct RtMotion
{
    std::uint64_t offset;
    std::string name;
    float frames;
    std::uint16_t fps, bone_count;
    std::size_t track_count = 0;
    std::vector<RtMotionBone> bones; // Empty if the embedded skeleton is external.
    std::vector<RtBoneClip> clips;
    std::vector<RtSequence> sequences;
    std::size_t animation_end; // First later section or the declared body end.
    RtSkeletonStatus binding = RtSkeletonStatus::missing_owner;
    std::optional<std::size_t> owner_index; // Index into motions. Never follows a base-list path.
    std::optional<std::size_t> first_slot; // In pointer table order, independent of file offsets.
};

struct RtMotionSlot
{
    enum class Kind { empty, motion, tree };
    Kind kind;
    std::uint16_t number;
    std::uint64_t offset;
    std::optional<std::size_t> motion_index;
    std::uint16_t switch_id = 0;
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
