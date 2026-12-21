#include "motion_keys.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace reclone::animation::keys
{
using core::BinaryReader;

static void check(bool valid)
{
    if (!valid) throw std::runtime_error("Invalid motion key.");
}

// Shared vector and quaternion layouts in the mot78 and mot458 key tables.
// Each reader decides which combinations it can use for its version.
Codec codec(unsigned code, bool rotation)
{
    if (code == 0) return {Kind::full, rotation ? 16u : 12u, 0, 0};
    if (code >= 0x21 && code <= 0x23) return {Kind::axis, 2, rotation ? 2u : 4u, 16};
    if (code >= 0x41 && code <= 0x43)
        return {Kind::axis, 4, rotation ? 0u : 3u, 0};
    if (!rotation && code == 0x24) return {Kind::uniform, 2, 2, 16};
    if (!rotation && code == 0x44) return {Kind::uniform, 4, 0, 0};
    if (rotation && code == 0xc0) return {Kind::full, 12, 0, 0};
    if ((!rotation && code != 0x20 && code != 0x40 && code != 0x80) ||
        code < 0x20 || code > 0x80 || (code & 15))
        return {Kind::unknown, 0, 0, 0};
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

Vec key(BinaryReader& r, const Codec& c, unsigned code, bool rotation, const std::array<float,8>& p)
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
        if (!rotation)
            v = c.bits ? Vec{p[1],p[2],p[3],0} : Vec{p[0],p[1],p[2],0};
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

Vec interpolate(Vec a, Vec b, float t, bool rot)
{
    if (rot && dot(a,b) < 0) for (auto& x : b) x = -x;
    for (unsigned i = 0; i < 4; ++i) a[i] += t*(b[i]-a[i]);
    if (rot)
    {
        const float length = std::sqrt(dot(a,a));
        check(length > 0 && std::isfinite(length));
        for (auto& x : a) x /= length;
    }
    for (auto x : a) check(std::isfinite(x));
    return a;
}
} // namespace reclone::animation::keys
