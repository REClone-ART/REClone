#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reclone::animation
{
enum class Channel { translation, rotation, scale };
struct TrackSample
{
    std::uint16_t joint;
    std::uint32_t name_hash;
    Channel channel;
    std::uint8_t encoding;
    // XYZ for a vector (fourth component unused), XYZW for a quaternion.
    // An unresolved vector encoding never supplies a guessed transform.
    std::optional<std::array<float, 4>> value;
};
struct MotionSample
{
    std::string name;
    float frame;
    std::vector<TrackSample> tracks;
    // Empty for embedded motions whose skeleton ownership is unresolved.
    std::vector<std::string> bone_names;
    std::vector<std::int16_t> bone_parents;
};

// Standalone MOT.78 or the motion entries of MOTLIST.99, in directory order.
// Returns raw joint-local channels, without applying animation trees or blending.
[[nodiscard]] std::vector<MotionSample> sample_mot78(std::span<const std::byte> file, float frame);
} // namespace reclone::animation
