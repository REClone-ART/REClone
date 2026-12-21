#pragma once

#include "reclone/core/binary_reader.hpp"

#include <array>

namespace reclone::animation::keys
{
using Vec = std::array<float, 4>;
enum class Kind { full, packed, axis, uniform, unknown };

struct Codec
{
    Kind kind;
    unsigned size, params, bits;
};

Codec codec(unsigned code, bool rotation);
float scalar(core::BinaryReader& reader);
float dot(const Vec& a, const Vec& b);
Vec key(core::BinaryReader& reader, const Codec& layout, unsigned code, bool rotation,
        const std::array<float, 8>& parameters);
Vec interpolate(Vec a, Vec b, float t, bool rotation);
} // namespace reclone::animation::keys
