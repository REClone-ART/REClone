#pragma once

#include "reclone/render/legacy_skeleton.hpp"

namespace reclone::render::mesh_detail
{
inline BoneMatrix multiply(const BoneMatrix& a, const BoneMatrix& b)
{
    BoneMatrix result{};
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 4; ++j)
            for (unsigned k = 0; k < 4; ++k)
                result[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
    return result;
}
} // namespace reclone::render::mesh_detail
