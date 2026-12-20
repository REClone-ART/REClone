#include "reclone/animation/mot78.hpp"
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
using Vec = std::array<float, 4>;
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

enum class Kind { full, packed, axis, uniform, disputed };
struct Codec
{
    Kind kind;
    unsigned size, params, bits;
};

// MOT.78 only. The same code can have a different layout in another family.
Codec codec(unsigned code, bool rotation)
{
    if (code == 0) return {Kind::full, rotation ? 16u : 12u, 0, 0};
    if (code >= 0x21 && code <= 0x23) return {Kind::axis, 2, rotation ? 2u : 4u, 16};
    if (code >= 0x41 && code <= 0x43)
        return {rotation ? Kind::axis : Kind::disputed, 4, 0, 0};
    if (!rotation && code == 0x24) return {Kind::uniform, 2, 2, 16};
    if (!rotation && code == 0x44) return {Kind::uniform, 4, 0, 0};
    if (rotation && code == 0xc0) return {Kind::full, 12, 0, 0};
    check(rotation || code == 0x20 || code == 0x40 || code == 0x80);
    check(code >= 0x20 && code <= 0x80 && !(code & 15));
    constexpr unsigned widths[]{5,8,10,13,16,18,21};
    return {Kind::packed, code >> 4, rotation ? 8u : 6u, widths[(code >> 4) - 2]};
}

float scalar(BinaryReader& r)
{
    const auto value = r.read_f32();
    check(std::isfinite(value));
    return value;
}

float dot(const Vec& a, const Vec& b)
{
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];
}

Vec key(BinaryReader r, const Codec& c, unsigned code, bool rotation, const std::array<float,8>& p)
{
    Vec v{};
    auto scaled = [](unsigned n, unsigned bits, float scale, float bias) {
        return float(n) * (1.f / float((1u << bits)-1)) * scale + bias;
    };
    if (c.kind == Kind::full)
        for (unsigned i = 0; i < c.size / 4; ++i) v[i] = scalar(r);
    else if (c.kind == Kind::uniform)
        v[0] = v[1] = v[2] = c.bits ? scaled(r.read_u16(), 16, p[0], p[1]) : scalar(r);
    else if (c.kind == Kind::axis)
    {
        const auto axis = (code & 15) - 1;
        if (!rotation) v = {p[1],p[2],p[3],0};
        v[axis] = c.bits ? scaled(r.read_u16(), 16, p[0], rotation ? p[1] : v[axis]) : scalar(r);
    }
    else
    {
        std::uint64_t word = 0;
        for (unsigned i = 0; i < c.size; ++i)
        {
            const unsigned pos = (c.size == 5 || c.size == 7) ? c.size-1-i : i;
            word |= std::uint64_t{r.read_u8()} << (pos*8);
        }
        const unsigned mask = (1u << c.bits) - 1;
        for (unsigned j = 0; j < 3; ++j)
        {
            const auto part = static_cast<unsigned>(word >> (j*c.bits)) & mask;
            v[j] = rotation ? float(part) * (p[j] * (1.f / float(mask))) + p[j+4]
                            : scaled(part, c.bits, p[j], p[j+3]);
        }
    }
    if (rotation && c.size != 16) v[3] = std::sqrt(std::max(0.f, 1.f-dot(v,v)));
    for (auto x : v) check(std::isfinite(x));
    if (rotation) check(std::abs(dot(v,v)-1.f) < 0.01f);
    return v;
}

void sample_track(Bytes bytes, BinaryReader& r, float time, TrackSample& out, std::size_t& budget)
{
    const auto tag = r.read_u32();
    const bool rot = out.channel == Channel::rotation;
    check((tag & 4095) == (rot ? 274u : 242u));
    out.encoding = static_cast<std::uint8_t>((tag >> 12) & 255);
    const auto c = codec(out.encoding, rot);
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
    if (c.kind == Kind::disputed)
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
        values.skip(c.size);
        auto b = key(values,c,out.encoding,rot,p);
        const float t = (time - start) / (end - start);
        if (rot && dot(a,b) < 0) for (auto& x : b) x = -x;
        for (unsigned i = 0; i < 4; ++i) a[i] += t*(b[i]-a[i]);
        if (rot)
        {
            const float length = std::sqrt(dot(a,a));
            check(length > 0 && std::isfinite(length));
            for (auto& x : a) x /= length;
        }
        for (auto x : a) check(std::isfinite(x));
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
