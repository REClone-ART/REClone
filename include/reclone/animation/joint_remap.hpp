#pragma once

#include "reclone/render/legacy_skeleton.hpp"

namespace reclone::animation
{
using Quaternion = std::array<float, 4>;
struct JointOutput
{
    std::string joint;
    std::uint8_t element, axis, order;
    float value;
};
struct JointEvaluation
{
    std::vector<float> cone_values;
    std::vector<JointOutput> outputs;
};

// JCNS.11 type 15, observed RE2 base-relative rotation drivers, summed outputs.
// Supply local rotation deltas from bind (XYZW). Absent joints use identity.
// Values precede application to the target rig. No pose is mutated.
[[nodiscard]] JointEvaluation evaluate_re2_remap(std::span<const std::byte> file,
                                                 const render::LegacySkinnedModel &mesh,
                                                 const std::map<std::string, Quaternion> &deltas = {});
} // namespace reclone::animation
