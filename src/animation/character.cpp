#include "reclone/animation/character.hpp"
#include "../render/bone_math.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>

namespace reclone::animation
{
namespace
{
using namespace render;
using render::mesh_detail::multiply;
using Channels = std::array<const TrackSample *, 3>;

void require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}

void affine(const BoneMatrix &m)
{
    for (auto v : m)
        require(std::isfinite(v), "Nonfinite joint matrix.");
    require(std::abs(m[3]) + std::abs(m[7]) + std::abs(m[11]) + std::abs(m[15] - 1) < .0001f,
            "Expected an affine transform.");
}

std::string_view parent(const std::vector<LegacyBone> &bones, std::size_t i)
{
    auto p = bones[i].parent;
    require(i ? p >= 0 && static_cast<std::size_t>(p) < i : p == -1, "Expected one parent-first tree.");
    return i ? std::string_view(bones[p].name) : std::string_view{};
}

BoneMatrix local_pose(BoneMatrix m, const Channels &channels)
{
    affine(m);
    if (channels[0])
        std::copy_n(channels[0]->value->begin(), 3, m.begin() + 12);
    if (!channels[1] && !channels[2])
        return m;
    // Decompose only positive, orthogonal bind bases. With row vectors the scale
    // factors are row lengths and the quaternion rotation matrix is transposed.
    Position scale{};
    for (unsigned i = 0; i < 3; ++i)
    {
        const auto j = i * 4;
        scale[i] = std::hypot(m[j], m[j + 1], m[j + 2]);
        require(scale[i] > 1e-8f && std::isfinite(scale[i]), "Invalid bind scale.");
        for (unsigned k = 0; k < 3; ++k)
            m[j + k] /= scale[i];
    }
    const float det = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) +
                      m[2] * (m[4] * m[9] - m[5] * m[8]);
    require(std::abs(det - 1) < 1e-5f, "Sheared or mirrored bind basis.");
    if (channels[1])
    {
        auto [x, y, z, w] = *channels[1]->value;
        const float norm = x * x + y * y + z * z + w * w;
        require(std::abs(norm - 1) < .01f, "Invalid joint quaternion.");
        const float k = 2 / norm;
        m[0] = 1 - k * (y * y + z * z);
        m[1] = k * (x * y + z * w);
        m[2] = k * (x * z - y * w);
        m[4] = k * (x * y - z * w);
        m[5] = 1 - k * (x * x + z * z);
        m[6] = k * (y * z + x * w);
        m[8] = k * (x * z + y * w);
        m[9] = k * (y * z - x * w);
        m[10] = 1 - k * (x * x + y * y);
    }
    if (channels[2])
        std::copy_n(channels[2]->value->begin(), 3, scale.begin());
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
            m[4 * i + j] *= scale[i];
    return m;
}
} // namespace

Pose evaluate_pose(const LegacySkinnedModel &mesh, const MotionSample &motion)
{
    Pose out;
    const auto &names = motion.bone_names;
    require(!names.empty() && names.size() == motion.bone_parents.size(),
            "Missing standalone motion skeleton.");
    std::map<std::string_view, std::size_t> ids;
    for (std::size_t i = 0; i < mesh.bones.size(); ++i)
    {
        require(!mesh.bones[i].name.empty() && ids.emplace(mesh.bones[i].name, i).second,
                "Invalid mesh bone names.");
        (void)parent(mesh.bones, i);
    }
    std::set<std::string_view> unique;
    std::vector<Channels> channels(mesh.bones.size());
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const auto p = motion.bone_parents[i];
        require(!names[i].empty() && unique.insert(names[i]).second, "Invalid motion bone names.");
        require(i ? p >= 0 && static_cast<std::size_t>(p) < i : p == -1, "Invalid motion hierarchy.");
        auto it = ids.find(names[i]);
        if (it == ids.end())
        {
            out.unmatched.push_back(names[i]);
            continue;
        }
        const auto expected = i ? std::string_view(names[p]) : std::string_view{};
        require(parent(mesh.bones, it->second) == expected, "Incompatible joint parents.");
        ++out.matched_bones;
    }
    require(ids.contains(names.front()), "Motion root is missing from the mesh.");
    std::set<std::pair<std::uint16_t, Channel>> seen;
    for (const auto &track : motion.tracks)
    {
        auto c = static_cast<unsigned>(track.channel);
        require(c < 3 && track.joint < names.size() && seen.emplace(track.joint, track.channel).second,
                "Invalid or duplicate channel.");
        auto it = ids.find(names[track.joint]);
        if (it == ids.end())
            ++out.unmatched_channels;
        else if (!track.value)
            out.unresolved.push_back(track);
        else
        {
            channels[it->second][c] = &track;
            ++out.applied_channels;
        }
    }
    for (std::size_t i = 0; i < mesh.bones.size(); ++i)
    {
        const auto &bone = mesh.bones[i];
        const auto m = local_pose(bone.local, channels[i]);
        out.global.push_back(i ? multiply(m, out.global[bone.parent]) : m);
        affine(out.global.back());
    }
    return out;
}

Character assemble_character(std::span<const LegacySkinnedModel> meshes,
                             std::span<const BoneMatrix> body_pose, std::size_t lod)
{
    require(!meshes.empty() && (body_pose.empty() || body_pose.size() == meshes.front().bones.size()),
            "Invalid body pose.");
    struct Joint
    {
        const LegacyBone *bone;
        std::string_view parent;
        BoneMatrix pose;
    };
    std::map<std::string_view, Joint> joints;
    Character result;
    for (const auto &mesh : meshes)
    {
        require(!mesh.bones.empty() && lod < mesh.lods.size(), "Part missing skeleton or selected LOD.");
        const auto &level = mesh.lods[lod];
        require(level.draw_count && level.first_draw <= mesh.draws.size() &&
                    level.draw_count <= mesh.draws.size() - level.first_draw,
                "Invalid part draw range.");
        const bool body = result.parts.empty();
        CharacterPart part{};
        part.selected = level;
        std::set<std::string_view> seen;
        for (std::size_t i = 0; i < mesh.bones.size(); ++i)
        {
            const auto &b = mesh.bones[i];
            const auto parent_name = parent(mesh.bones, i);
            require(!b.name.empty() && seen.insert(b.name).second, "Duplicate part bone.");
            auto it = joints.find(b.name);
            BoneMatrix pose;
            if (it != joints.end())
            {
                const auto &joint = it->second;
                require(i ? joint.parent == parent_name : !joint.parent.empty(),
                        "Incompatible attachment hierarchy.");
                for (unsigned j = 0; j < 16; ++j)
                    require(std::abs(b.global[j] - joint.bone->global[j]) <= .001f,
                            "Incompatible shared bind transforms.");
                // Apply the shared bone's change from bind, retaining each part's small bind offset.
                pose = multiply(b.global, multiply(joint.bone->inverse_bind, joint.pose));
                ++part.shared_bones;
            }
            else
            {
                require(body || i > 0, "Attachment root is missing.");
                pose = body ? (body_pose.empty() ? b.global : body_pose[i])
                            : multiply(b.local, part.global[b.parent]);
                joints.emplace(b.name, Joint{&b, parent_name, pose});
            }
            affine(pose);
            part.global.push_back(pose);
        }
        require(part.shared_bones < mesh.bones.size(), "No distinct bones in attachment.");
        part.positions = skin_positions(mesh, part.global);
        result.parts.push_back(std::move(part));
    }
    result.distinct_bones = joints.size();
    return result;
}
} // namespace reclone::animation
