#pragma once

#include "reclone/animation/mot78.hpp"
#include "reclone/render/legacy_skeleton.hpp"

namespace reclone::animation
{
struct Pose
{
    std::vector<render::BoneMatrix> global;
    std::vector<std::string> unmatched;
    std::vector<TrackSample> unresolved;
    std::size_t matched_bones = 0, applied_channels = 0, unmatched_channels = 0;
};

// Apply absolute local channels only to a compatible, named skeleton.
// Missing or unresolved channels keep their corresponding mesh bind components.
[[nodiscard]] Pose evaluate_pose(const render::LegacySkinnedModel &mesh, const MotionSample &motion);

struct CharacterPart
{
    std::vector<render::BoneMatrix> global;
    std::vector<render::Position> positions;
    render::LegacyLod selected;
    std::size_t shared_bones = 0;
};

struct Character
{
    std::size_t distinct_bones = 0;
    std::vector<CharacterPart> parts; // In input order, including the body.
};

// Bind a body followed by explicitly selected attachments in the same model space.
// Supply a pose in body bone order or an empty span for bind pose.
[[nodiscard]] Character assemble_character(std::span<const render::LegacySkinnedModel> meshes,
                                           std::span<const render::BoneMatrix> body_pose, std::size_t lod);

struct PosedCharacter
{
    Pose pose; // Distinct bones in first occurrence order, starting with the body.
    Character character;
};

// Resolve motion channels against the combined rig, then skin each part in its own bind space.
[[nodiscard]] PosedCharacter pose_character(std::span<const render::SkinnedModel> meshes,
                                            const MotionSample &motion, std::size_t lod);
} // namespace reclone::animation
