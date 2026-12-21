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
    // A channel absent from the body must drive the attachment exactly once.
    MotionSample with_tip{"part", 0, {}, {"root", "neck", "tip"}, {-1, 0, 1}};
    with_tip.tracks = {{0, 0, Channel::translation, 0, V{2, 0, 0, 0}},
                       {2, 0, Channel::translation, 0, V{4, 0, 0, 0}}};
    check(evaluate_pose(body, with_tip).unmatched_channels == 1);
    const auto combined = pose_character(parts, with_tip, 0);
    check(combined.pose.applied_channels == 2 && combined.pose.unmatched.empty());
    check(combined.character.parts[1].positions[0][0] == 7);
    check(combined.pose.global.size() == 3 && combined.pose.global[2][12] == 7);
    auto shifted = parts;
    shifted[1].bones[0].global[12] += 0.0005f;
    const auto adjusted = pose_character(shifted, with_tip, 0);
    check(std::abs(adjusted.character.parts[1].positions[0][0] - 7.0005f) < 1e-5f);

    // A shared joint may omit a helper only if the nearest represented ancestor agrees.
    auto compact = parts;
    compact[0].bones.push_back({"helper", 1, identity, shift(1), shift(-1)});
    compact[0].bones.push_back({"jaw", 2, shift(1), shift(2), shift(-2)});
    compact[1].bones.push_back({"jaw", 0, shift(1), shift(2), shift(-2)});
    check(pose_character(compact, with_tip, 0).character.parts[1].shared_bones == 2);
    rejected([&] { (void)assemble_character(compact, {}, 0); });
    compact[1].bones.back().parent = 1;
    rejected([&] { (void)pose_character(compact, with_tip, 0); });
    compact[1].bones.back().parent = 0;
    compact[1].bones.push_back({"helper", 0, identity, shift(1), shift(-1)});
    rejected([&] { (void)pose_character(compact, with_tip, 0); });
    const MotionSample only_root{"other", 0, {}, {"root"}, {-1}};
    rejected([&] { (void)pose_character(parts, only_root, 0); });
    rejected([&] { (void)assemble_character(parts, {}, 1); });
    parts[1].bones[0].global[12] = 1.01f;
    rejected([&] { (void)assemble_character(parts, {}, 0); });
    rejected([&] { (void)pose_character(parts, with_tip, 0); });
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
