#pragma once

#include "reclone/animation/motion_sample.hpp"

namespace reclone::animation
{
// Sample standalone RE3 RT MOT.492 local channels. Missing values are unsupported
// encodings. Embedded motions require a separate skeleton ownership decision.
[[nodiscard]] MotionSample sample_mot492(std::span<const std::byte> file, float frame);
} // namespace reclone::animation
