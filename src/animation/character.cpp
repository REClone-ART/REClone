#include "reclone/animation/character.hpp"
#include "../render/bone_math.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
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

std::vector<Channels> bind_channels(const SkinnedModel &mesh, const MotionSample &motion, Pose &out)
{
    const auto &names = motion.bone_names;
    require(!names.empty() && names.size() == motion.bone_parents.size(),
            "Missing motion skeleton.");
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
    return channels;
}

// An RT part can omit intermediate helpers. The first ancestor still present
// in the part must be the declared parent. Its global bind must agree too.
bool shared_parent_matches(const std::vector<LegacyBone> &rig, std::size_t joint,
                           std::string_view expected, const std::set<std::string_view> &part_names,
                           bool allow_omissions)
{
    auto index = rig[joint].parent;
    while (allow_omissions && index >= 0 && !part_names.contains(rig[index].name))
        index = rig[index].parent;
    return index >= 0 && rig[index].name == expected;
}

PosedCharacter build_character(std::span<const SkinnedModel> meshes, std::span<const BoneMatrix> body_pose,
                                const MotionSample *motion, std::size_t lod)
{
    require(!meshes.empty() && (body_pose.empty() || body_pose.size() == meshes.front().bones.size()),
            "Invalid body pose.");
    SkinnedModel rig;
    std::map<std::string_view, std::size_t> joints;
    std::vector<std::vector<std::size_t>> indices;
    PosedCharacter result;
    for (const auto &mesh : meshes)
    {
        require(!mesh.bones.empty() && lod < mesh.lods.size(), "Part missing skeleton or selected LOD.");
        const auto &level = mesh.lods[lod];
        require(level.draw_count && level.first_draw <= mesh.draws.size() &&
                    level.draw_count <= mesh.draws.size() - level.first_draw,
                "Invalid part draw range.");
        auto &part = result.character.parts.emplace_back();
        part.selected = level;
        auto &ids = indices.emplace_back();
        std::set<std::string_view> names;
        for (const auto &bone : mesh.bones)
            require(!bone.name.empty() && names.insert(bone.name).second, "Duplicate part bone.");
        for (std::size_t i = 0; i < mesh.bones.size(); ++i)
        {
            const auto &bone = mesh.bones[i];
            const auto expected = parent(mesh.bones, i);
            auto [it, added] = joints.emplace(bone.name, rig.bones.size());
            const auto id = it->second;
            if (added)
            {
                require(i || id == 0, "Attachment root is missing.");
                require(id <= std::numeric_limits<std::int16_t>::max(), "Combined skeleton too large.");
                rig.bones.push_back(bone);
                if (i) rig.bones.back().parent = static_cast<std::int16_t>(ids.at(bone.parent));
            }
            else
            {
                const auto &shared = rig.bones[id];
                require(i ? shared_parent_matches(rig.bones, id, expected, names, motion != nullptr)
                          : shared.parent >= 0, "Incompatible attachment hierarchy.");
                for (unsigned j = 0; j < 16; ++j)
                    require(std::abs(bone.global[j] - shared.global[j]) <= .001f,
                            "Incompatible shared bind transforms.");
                ++part.shared_bones;
            }
            ids.push_back(id);
        }
        require(part.shared_bones < mesh.bones.size(), "No distinct bones in attachment.");
    }
    result.character.distinct_bones = rig.bones.size();
    auto &pose = result.pose;
    std::vector<Channels> channels;
    if (motion)
    {
        channels = bind_channels(rig, *motion, pose);
        require(rig.bones.size() == 1 || pose.matched_bones > 1, "Only the motion root matches this rig.");
    }
    for (std::size_t p = 0; p < meshes.size(); ++p)
    {
        const auto &mesh = meshes[p];
        auto &part = result.character.parts[p];
        for (std::size_t i = 0; i < mesh.bones.size(); ++i)
        {
            const auto id = indices[p][i];
            const auto &bone = mesh.bones[i];
            BoneMatrix global;
            if (id < pose.global.size())
            {
                // Preserve this part's small bind offset while applying the canonical joint's change.
                global = multiply(bone.global, multiply(rig.bones[id].inverse_bind, pose.global[id]));
            }
            else
            {
                if (!motion && !p)
                    global = body_pose.empty() ? bone.global : body_pose[i];
                else
                {
                    const auto local = motion ? local_pose(bone.local, channels[id]) : bone.local;
                    global = i ? multiply(local, part.global[bone.parent]) : local;
                }
                pose.global.push_back(global);
            }
            affine(global);
            part.global.push_back(global);
        }
        part.positions = skin_positions(mesh, part.global);
    }
    return result;
}
} // namespace

Pose evaluate_pose(const LegacySkinnedModel &mesh, const MotionSample &motion)
{
    Pose out;
    const auto channels = bind_channels(mesh, motion, out);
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
    return build_character(meshes, body_pose, nullptr, lod).character;
}

PosedCharacter pose_character(std::span<const SkinnedModel> meshes, const MotionSample &motion,
                              std::size_t lod)
{
    return build_character(meshes, {}, &motion, lod);
}
} // namespace reclone::animation
