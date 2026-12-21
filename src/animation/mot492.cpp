#include "reclone/animation/mot492.hpp"
#include "reclone/resource/re3_rt_motion.hpp"
#include "motion_keys.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace reclone::animation
{
namespace
{
using core::BinaryReader;
using Bytes = std::span<const std::byte>;

void require(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

// Key buffers follow the track headers. A single constant can be referenced
// from several bones, but unrelated fields may not overlap.
class Payload
{
    struct Range
    {
        std::size_t start, end;
        std::uint32_t shared_tag;
    };
    Bytes body;
    std::size_t first;
    std::vector<Range> ranges;

public:
    Payload(Bytes animation, std::size_t begin) : body(animation), first(begin) {}

    BinaryReader field(std::uint32_t at, std::size_t size, std::uint32_t shared_tag = 0)
    {
        require(at >= first && at <= body.size() && size <= body.size() - at,
                "MOT.492 field outside animation data.");
        ranges.push_back({at, at + size, shared_tag});
        return BinaryReader(body.subspan(at, size));
    }

    void validate()
    {
        std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) {
            return a.start < b.start;
        });
        for (std::size_t i = 1; i < ranges.size(); ++i)
        {
            const auto& a = ranges[i-1];
            const auto& b = ranges[i];
            require(a.end <= b.start || (a.shared_tag && a.shared_tag == b.shared_tag &&
                    a.start == b.start && a.end == b.end), "Overlapping MOT.492 fields.");
        }
    }
};

void sample_track(BinaryReader& row, Payload& payload, TrackSample& out, float frame,
                  float last_frame, std::size_t& remaining)
{
    const auto tag = row.read_u32();
    const auto count = row.read_u32();
    const auto times = row.read_u32();
    const auto values = row.read_u32();
    const auto params = row.read_u32();
    const bool rotation = out.channel == Channel::rotation;
    require((tag & 4095) == (rotation ? 0x112u : 0xf2u), "Wrong MOT.492 channel solver.");
    require(count <= remaining, "MOT.492 key budget exceeded.");
    remaining -= count;
    // The directory accepts only index types 2 and 4 and requires a time
    // table for every multi-key track.
    const bool wide = (tag >> 20) == 4;
    auto indices = times ? payload.field(times, count * (wide ? 2u : 1u)) : BinaryReader(Bytes{});
    out.encoding = static_cast<std::uint8_t>((tag >> 12) & 255);
    const auto layout = keys::codec(out.encoding, rotation);
    const bool supported = layout.kind != keys::Kind::unknown &&
        (out.channel != Channel::scale || out.encoding == 0);

    // Keep an opaque field's start as a boundary without inferring its extent.
    if (!supported)
    {
        (void)payload.field(values, 1);
        if (params) (void)payload.field(params, 1);
    }
    std::array<float, 8> coefficients{};
    if (supported)
    {
        require(bool(params) == bool(layout.params), "Unexpected MOT.492 parameter pointer.");
        if (params)
        {
            auto source = payload.field(params, layout.params * 4);
            for (unsigned j = 0; j < layout.params; ++j) coefficients[j] = keys::scalar(source);
        }
    }
    auto data = supported ? payload.field(values, count * layout.size, count == 1 ? tag : 0)
                          : BinaryReader(Bytes{});

    unsigned previous_frame = 0;
    keys::Vec previous{};
    for (unsigned i = 0; i < count; ++i)
    {
        const unsigned at = !times ? 0 : wide ? indices.read_u16() : indices.read_u8();
        require((i ? at > previous_frame : at == 0) && at <= last_frame,
                "Invalid MOT.492 frame indices.");
        if (supported)
        {
            // Validate every key, even past the requested frame. Align signs
            // along the whole curve so exact quaternion keys are continuous.
            auto value = keys::key(data, layout, out.encoding, rotation, coefficients);
            if (rotation && i && keys::dot(previous, value) < 0)
                for (auto& x : value) x = -x;
            if (at <= frame)
                out.value = value;
            else if (previous_frame < frame)
                out.value = keys::interpolate(previous, value,
                    (frame - previous_frame) / (at - previous_frame), rotation);
            previous = value;
        }
        previous_frame = at;
    }
}

MotionSample sample_motion(Bytes file, const resource::RtMotionDirectory& directory,
                           const resource::RtMotion& motion, float frame)
{
    require(std::isfinite(frame) && frame >= 0, "Invalid MOT.492 frame.");
    if (!motion.owner_index)
        throw std::runtime_error(std::string("Unresolved MOT.492 skeleton: ") +
                                 resource::skeleton_status_name(motion.binding));
    const auto& owner = directory.motions.at(*motion.owner_index);
    MotionSample sample{motion.name, std::min(frame, motion.frames), {}, {}, {}};
    for (const auto& bone : owner.bones)
    {
        sample.bone_names.push_back(bone.name);
        sample.bone_parents.push_back(static_cast<std::int16_t>(bone.parent));
    }

    const auto body = file.subspan(static_cast<std::size_t>(motion.offset), motion.animation_end);
    auto first = 128 + motion.clips.size() * 12;
    for (const auto& clip : motion.clips)
    {
        require(clip.weight == 255, "Unsupported partial MOT.492 joint weight.");
        require(clip.track_offset >= first, "Overlapping or unordered MOT.492 track headers.");
        first = clip.track_offset + 20u * std::popcount(clip.channels);
    }
    require(first <= body.size(), "MOT.492 headers exceed animation data.");
    Payload payload(body, first);
    std::size_t budget = 16000000;
    sample.tracks.reserve(motion.track_count);
    for (const auto& clip : motion.clips)
    {
        BinaryReader rows(body.subspan(clip.track_offset));
        for (unsigned i = 0; i < 3; ++i)
        {
            if (!(clip.channels & (1u << i))) continue;
            TrackSample track{clip.joint, clip.hash, static_cast<Channel>(i), 0, {}};
            sample_track(rows, payload, track, sample.frame, motion.frames, budget);
            sample.tracks.push_back(std::move(track));
        }
    }
    payload.validate();
    return sample;
}
} // namespace

MotionSample sample_mot492(Bytes file, float frame)
{
    require(BinaryReader(file).read_u32() == 492, "Expected standalone MOT.492.");
    const auto directory = resource::read_re3_rt_motion_directory(file);
    return sample_motion(file, directory, directory.motions.at(0), frame);
}

ListSample sample_motlist524(Bytes file, std::size_t slot, float frame)
{
    require(BinaryReader(file).read_u32() == 524, "Expected MOTLIST.524.");
    const auto directory = resource::read_re3_rt_motion_directory(file);
    require(slot < directory.slots.size(), "MOTLIST.524 slot out of range.");
    const auto& entry = directory.slots[slot];
    require(entry.motion_index.has_value(), "Expected an embedded MOT.492 in this slot.");
    const auto& motion = directory.motions.at(*entry.motion_index);
    auto sample = sample_motion(file, directory, motion, frame);
    const auto& owner = directory.motions.at(*motion.owner_index);
    return {std::move(sample), slot, *entry.motion_index, owner.first_slot.value(), *motion.owner_index,
            entry.number, entry.switch_id, motion.offset, owner.offset};
}
} // namespace reclone::animation
