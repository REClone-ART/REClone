#pragma once

#include "reclone/animation/motion_sample.hpp"

namespace reclone::animation
{
// Standalone MOT.78 or the motion entries of MOTLIST.99, in directory order.
// Returns raw joint-local channels, without applying animation trees or blending.
[[nodiscard]] std::vector<MotionSample> sample_mot78(std::span<const std::byte> file, float frame);
} // namespace reclone::animation
