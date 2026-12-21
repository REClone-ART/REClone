#include "reclone/animation/mot78.hpp"
#include "motion_keys.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/resource/legacy_directories.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace reclone::animation
{
namespace
{
using Bytes = std::span<const std::byte>;
using core::BinaryReader;

void check(bool valid)
{
    if (!valid) throw std::runtime_error("Invalid or unsupported MOT.78 track.");
}

BinaryReader table(Bytes b, std::uint64_t at, std::uint64_t size)
{
    check(at >= 116 && at <= b.size() && size <= b.size() - at);
    return BinaryReader(b.subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(size)));
}

using namespace keys;

void sample_track(Bytes bytes, BinaryReader& r, float time, TrackSample& out, std::size_t& budget)
{
    const auto tag = r.read_u32();
    const bool rot = out.channel == Channel::rotation;
    check((tag & 4095) == (rot ? 274u : 242u));
    out.encoding = static_cast<std::uint8_t>((tag >> 12) & 255);
    const auto c = codec(out.encoding, rot);
    check(c.kind != Kind::unknown);
    const auto count = r.read_u32();
    const auto frames = r.read_u32();
    const auto data = r.read_u32();
    const auto params = r.read_u32();
    check(count && count <= budget && (frames || count == 1));
    budget -= count;
    const unsigned type = tag >> 20;
    check(type == 2 || type == 4 || type == 5);
    unsigned left = 0, start = 0, end = 0;
    if (frames)
    {
        const unsigned width = type == 2 ? 1 : type == 4 ? 2 : 4;
        auto f = table(bytes, frames, std::uint64_t{count}*width);
        unsigned prev = 0;
        for (unsigned j = 0; j < count; ++j)
        {
            const unsigned frame = width == 1 ? f.read_u8() : width == 2 ? f.read_u16() : f.read_u32();
            check(j ? frame > prev : frame == 0);
            if (frame <= time) { left = j; start = frame; }
            else if (!end) end = frame;
            prev = frame;
        }
    }
    auto values = table(bytes, data, std::uint64_t{count}*c.size);
    if (!rot && out.encoding >= 0x41 && out.encoding <= 0x43)
    {
        // Both readers require at least three floats. Do not select a fourth.
        (void)table(bytes, params, 12);
        return;
    }
    std::array<float,8> p{};
    if (c.params)
    {
        auto source = table(bytes, params, c.params*4);
        for (unsigned i = 0; i < c.params; ++i) p[i] = scalar(source);
    }
    values.seek(std::size_t{left}*c.size);
    auto a = key(values,c,out.encoding,rot,p);
    if (end && time > start)
    {
        auto b = key(values,c,out.encoding,rot,p);
        const float t = (time - start) / (end - start);
        a = interpolate(a, b, t, rot);
    }
    out.value = a;
}
} // namespace

std::vector<MotionSample> sample_mot78(Bytes file, float frame)
{
    check(std::isfinite(frame) && frame >= 0 && file.size() <= 128u << 20);
    const auto directory = resource::read_re3_motion_directory(file);
    check(directory.list_paths.empty());
    BinaryReader header(file);
    auto end = file.size();
    if (header.read_u32() == 99)
    {
        header.seek(24);
        end = static_cast<std::size_t>(header.read_u64());
    }
    std::size_t budget = 16000000;
    std::vector<MotionSample> results;
    for (const auto& motion : directory.motions)
    {
        auto bytes = file.subspan(motion.source_offset, end - motion.source_offset);
        BinaryReader h(bytes);
        h.seek(24);
        auto clips = table(bytes, h.read_u64(), motion.clips*12);
        MotionSample pose{motion.name, std::min(frame, motion.frames), {}, motion.bone_names, motion.bone_parents};
        while (!clips.eof())
        {
            const auto joint = clips.read_u16();
            const auto flags = clips.read_u8();
            clips.skip(1);
            const auto hash = clips.read_u32();
            auto rows = table(bytes, clips.read_u32(), std::popcount(flags)*20);
            for (unsigned i = 0; i < 3; ++i)
            {
                if (!(flags & (1u << i))) continue;
                TrackSample track{joint,hash,static_cast<Channel>(i),0,{}};
                sample_track(bytes, rows, pose.frame, track, budget);
                pose.tracks.push_back(track);
            }
        }
        results.push_back(std::move(pose));
    }
    return results;
}
} // namespace reclone::animation
