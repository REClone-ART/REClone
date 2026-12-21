#pragma once

#include "reclone/animation/motion_sample.hpp"

namespace reclone::animation
{
// Sample standalone RE3 RT MOT.492 local channels. Missing values are unsupported
// encodings. List entries use the separate slot API below.
[[nodiscard]] MotionSample sample_mot492(std::span<const std::byte> file, float frame);

struct ListSample
{
    MotionSample sample;
    std::size_t slot, motion_index, owner_slot, owner_index;
    std::uint16_t number, switch_id;
    std::uint64_t motion_offset, owner_offset;
};

// Select by zero-based file slot. A tree, empty slot or unresolved rig cannot be sampled.
[[nodiscard]] ListSample sample_motlist524(std::span<const std::byte> file, std::size_t slot, float frame);
} // namespace reclone::animation
