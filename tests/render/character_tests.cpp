#include "reclone/animation/character.hpp"

#include <cmath>
#include <stdexcept>

namespace
{
void check(bool valid)
{
    if (!valid)
        throw std::runtime_error("Incorrect pose or attachment.");
}

template <class T> void rejected(T test)
{
    try
    {
        test();
    }
    catch (const std::runtime_error &)
    {
        return;
    }
    throw std::runtime_error("Unsafe binding accepted.");
}
} // namespace

int main()
{
    using namespace reclone::render;
    using namespace reclone::animation;
    const BoneMatrix identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    auto shift = [&](float x) {
        auto m = identity;
        m[12] = x;
        return m;
    };
    LegacySkinnedModel body{};
    body.bones = {{"root", -1, identity, identity, identity}, {"neck", 0, shift(1), shift(1), shift(-1)}};
    body.lods.push_back({0, 0, 1});
    body.draws.resize(1);
    LegacySkinnedModel head = body;
    head.bones = {{"neck", -1, shift(1), shift(1), shift(-1)}, {"tip", 0, shift(1), shift(2), shift(-2)}};
    head.positions = {{2, 0, 0}};
    head.palette = {1};
    head.skin.push_back({{0}, {255}});
    using V = std::array<float, 4>;
    MotionSample sample{"test", 1, {}, {"root", "missing", "neck"}, {-1, 0, 0}};
    sample.tracks = {{0, 0, Channel::translation, 0, V{3, 0, 0, 0}},
                     {0, 0, Channel::rotation, 0, V{0, 0, .70710678f, .70710678f}},
                     {0, 0, Channel::scale, 0, V{2, 1, 1, 0}},
                     {1, 0, Channel::translation, 0, V{10, 0, 0, 0}},
                     {2, 0, Channel::translation, 0x43, {}}};
    const auto pose = evaluate_pose(body, sample);
    check(pose.matched_bones == 2 && pose.unmatched_channels == 1 && pose.unresolved.size() == 1 &&
          pose.applied_channels == 3 && pose.unmatched.at(0) == "missing");
    std::array parts{body, head};
    const auto assembled = assemble_character(parts, pose.global, 0);
    check(assembled.distinct_bones == 3 && assembled.parts.at(1).shared_bones == 1);
    const auto tip = assembled.parts[1].positions.at(0);
    check(std::abs(tip[0] - 3) < 1e-5f && std::abs(tip[1] - 4) < 1e-5f && tip[2] == 0);
    rejected([&] { (void)assemble_character(parts, {}, 1); });
    parts[1].bones[0].global[12] = 1.01f;
    rejected([&] { (void)assemble_character(parts, {}, 0); });
    parts[1] = body;
    rejected([&] { (void)assemble_character(parts, {}, 0); });
    sample.bone_parents[2] = 1;
    rejected([&] { (void)evaluate_pose(body, sample); });
    sample.bone_parents[2] = 0;
    sample.tracks.push_back(sample.tracks.front());
    rejected([&] { (void)evaluate_pose(body, sample); });
    sample.tracks.clear();
    sample.bone_names[2] = "root";
    rejected([&] { (void)evaluate_pose(body, sample); });
    rejected([&] { (void)evaluate_pose(body, {}); });
}
