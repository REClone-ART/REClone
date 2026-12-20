#include "reclone/render/legacy_skeleton.hpp"

#include <cmath>
#include <stdexcept>

int main()
{
    using namespace reclone::render;
    const BoneMatrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    LegacySkinnedModel model{};
    model.positions.push_back({2, 0, 0});
    model.bones.resize(2);
    for (auto& bone : model.bones) bone.inverse_bind = identity;
    model.bones[1].inverse_bind[12] = -1;
    model.palette = {1, 0};
    model.skin.push_back({{0, 1, 255}, {85, 170}});
    // Rotate the child 90 degrees about its bind origin at X = 1.
    const std::array<BoneMatrix, 2> pose{identity, BoneMatrix{0,1,0,0, -1,0,0,0, 0,0,1,0, 1,0,0,1}};
    const auto p = skin_positions(model, pose).at(0);
    if (std::abs(p[0] - 5.f / 3) > 1e-6f || std::abs(p[1] - 1.f / 3) > 1e-6f || p[2] != 0)
        throw std::runtime_error("Incorrect skinning transform order or weight.");
    try { (void)skin_positions(model, {}); }
    catch (const std::runtime_error&) { return 0; }
    return 1;
}
