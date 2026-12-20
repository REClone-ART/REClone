#include "reclone/render/legacy_skeleton.hpp"
#include "reclone/resource/game_profile.hpp"
#include "mesh_streams.hpp"

#include <map>
#include <set>

namespace reclone::render
{
namespace
{
using namespace mesh_detail;

BoneMatrix matrix(BinaryReader& reader)
{
    BoneMatrix result;
    for (auto& value : result) value = scalar(reader);
    return result;
}

BoneMatrix multiply(const BoneMatrix& a, const BoneMatrix& b)
{
    BoneMatrix result{};
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 4; ++j)
            for (unsigned k = 0; k < 4; ++k)
                result[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
    return result;
}

void read_bones(LegacySkinnedModel& model, Bytes mesh, std::uint64_t offset,
                std::uint64_t materials, std::uint64_t names, std::uint64_t strings,
                std::uint64_t buffer, unsigned labels, unsigned slots)
{
    auto header = section(mesh, offset, 48);
    const auto count = header.read_u32();
    const auto palette = header.read_u32();
    require(count && count <= 4096 && palette && palette <= 256 && palette <= count &&
            labels == count + slots, "Unsupported skeleton dimensions.");
    header.skip(8);
    const auto hierarchy = header.read_u64();
    const auto local = header.read_u64();
    const auto global = header.read_u64();
    const auto inverse = header.read_u64();
    const auto fits = [](std::uint64_t at, unsigned size, std::uint64_t end) {
        return at <= end && size <= end - at;
    };
    require(fits(offset, 48 + palette * 2, hierarchy) && fits(hierarchy, count * 16, local) &&
            fits(local, count * 64, global) && fits(global, count * 64, inverse) &&
            fits(inverse, count * 64, materials) && fits(materials, slots * 2, names) &&
            fits(names, count * 2, strings) && fits(strings, labels * 8, buffer) && buffer < mesh.size(),
            "Invalid skeleton table order.");

    auto remap = section(mesh, offset + 48, palette * 2);
    std::set<std::uint16_t> seen;
    while (!remap.eof())
    {
        const auto id = remap.read_u16();
        require(id < count && seen.insert(id).second, "Invalid bone palette.");
        model.palette.push_back(id);
    }
    auto offsets = section(mesh, strings, labels * 8);
    std::vector<std::string> text;
    while (!offsets.eof())
    {
        const auto at = offsets.read_u64();
        require(at >= strings + labels * 8, "Invalid mesh name pointer.");
        text.push_back(label(mesh.first(static_cast<std::size_t>(buffer)), at, false));
    }
    auto slots_table = section(mesh, materials, slots * 2);
    auto bone_table = section(mesh, names, count * 2);
    seen.clear();
    auto read_name = [&](BinaryReader& table) {
        const auto index = table.read_u16();
        require(index < labels && seen.insert(index).second, "Invalid name remap.");
        return text[index];
    };
    while (!slots_table.eof()) model.material_names.push_back(read_name(slots_table));

    auto links = section(mesh, hierarchy, count * 16);
    auto locals = section(mesh, local, count * 64);
    auto globals = section(mesh, global, count * 64);
    auto inverses = section(mesh, inverse, count * 64);
    for (unsigned i = 0; i < count; ++i)
    {
        require(links.read_u16() == i, "Invalid bone index.");
        const auto parent = links.read_i16();
        require(i == 0 ? parent == -1 : parent >= 0 && static_cast<unsigned>(parent) < i,
                "Expected one parent-first hierarchy.");
        links.skip(12);
        model.bones.push_back({read_name(bone_table), parent, matrix(locals), matrix(globals), matrix(inverses)});
        const auto& bone = model.bones.back();
        const auto bind = multiply(bone.inverse_bind, bone.global);
        const auto world = parent < 0 ? bone.local : multiply(bone.local, model.bones[parent].global);
        for (unsigned j = 0; j < 16; ++j)
        {
            require(std::abs(bind[j] - (j % 5 == 0 ? 1.f : 0.f)) <= 0.001f &&
                    std::abs(world[j] - bone.global[j]) <= 0.001f, "Inconsistent bind transforms.");
        }
    }
}

void read_planes(LegacySkinnedModel& model, Bytes mesh, const Geometry& g, unsigned vertices)
{
    const unsigned planes = model.has_uv1 ? 5 : 4;
    auto headers = section(mesh, g.elements, planes * 8);
    constexpr unsigned strides[]{12, 8, 4, 4, 16};
    std::uint64_t extent = 0;
    for (unsigned i = 0; i < planes; ++i)
    {
        const auto tag = i + 1 == planes ? 4u : i;
        require(headers.read_u16() == tag && headers.read_u16() == strides[tag] &&
                headers.read_u32() == extent, "Invalid skin vertex plane.");
        extent += std::uint64_t{vertices} * strides[tag];
    }
    require(extent <= g.vertex_bytes && g.vertex_bytes - extent < 16, "Skin vertex size mismatch.");
    auto data = section(mesh, g.vertices, extent);
    model.positions.reserve(vertices);
    for (unsigned i = 0; i < vertices; ++i) model.positions.push_back(position(data));
    model.attributes.resize(vertices);
    for (auto& vertex : model.attributes)
    {
        vertex.normal = direction(data, vertex.packed_normal);
        vertex.tangent = direction(data, vertex.packed_tangent);
    }
    for (auto& v : model.attributes) v.uv0 = {uv_component(data), uv_component(data)};
    if (model.has_uv1)
        for (auto& v : model.attributes) v.uv1 = {uv_component(data), uv_component(data)};

    model.skin.resize(vertices);
    for (auto& skin : model.skin)
    {
        for (auto& index : skin.palette_indices) index = data.read_u8();
        unsigned sum = 0;
        for (unsigned i = 0; i < 8; ++i)
        {
            skin.weights[i] = data.read_u8();
            require(!skin.weights[i] || skin.palette_indices[i] < model.palette.size(), "Invalid weighted joint.");
            sum += skin.weights[i];
        }
        require(sum == 255, "Invalid bone weight sum.");
    }
}
} // namespace

LegacySkinnedModel read_legacy_skinned_model(Bytes mesh, std::uint32_t version)
{
    require((version == 1808312334 || version == 1902042334) && mesh.size() <= 128u << 20,
            "Unsupported skinned mesh version or size.");
    (void)resource::read_legacy_render_header("mesh", version, mesh, mesh.size());
    auto header = section(mesh, 16, 120);
    require(header.read_u16() == 3, "Unsupported skinned mesh flags.");
    const auto labels = header.read_u16();
    header.skip(4);
    const auto layout = header.read_u64();
    const auto shadows = header.read_u64();
    require(!header.read_u64(), "Unexpected occluder section.");
    const auto skeleton = header.read_u64();
    header.skip(24); // Auxiliary normal, blend and bounds data are outside this reader.
    const auto buffer = header.read_u64();
    require(!header.read_u64(), "Unexpected mesh float section.");
    const auto materials = header.read_u64();
    const auto bones = header.read_u64();
    require(!header.read_u64(), "Unexpected blend name section.");
    const auto strings = header.read_u64();

    auto data = section(mesh, layout, 72);
    const auto levels = data.read_u8();
    const auto slots = data.read_u8();
    const auto uv = data.read_u8();
    require(layout >= 136 && levels && levels <= 16 && slots && (uv == 1 || uv == 2) &&
            data.read_u8() == 1, "Unsupported skinned mesh layout.");
    const auto first_draws = data.read_u16();
    require(first_draws && !data.read_u8(), "Expected 16-bit mesh indices.");
    data.skip(57);
    const auto table = data.read_u64();
    auto offsets = section(mesh, table, levels * 8);
    const auto limit = shadows ? shadows : skeleton;
    require(table >= layout + 72 && table + levels * 8 <= limit && limit <= skeleton,
            "Invalid skinned LOD extent.");

    LegacySkinnedModel model{};
    model.has_uv1 = uv == 2;
    read_bones(model, mesh, skeleton, materials, bones, strings, buffer, labels, slots);
    const auto g = buffers(mesh, buffer, model.has_uv1 ? 5 : 4);
    DrawReader draws{section(mesh, g.indices, g.index_bytes), 0, g.vertex_bytes / (uv == 2 ? 44u : 40u), slots};
    std::map<std::uint64_t, LegacyLod> unique;
    while (!offsets.eof())
    {
        const auto at = offsets.read_u64();
        require(at >= table + levels * 8 && at < limit, "Invalid LOD pointer.");
        auto [it, fresh] = unique.try_emplace(at);
        if (fresh)
        {
            auto level = section(mesh, at, 16);
            level.skip(4);
            auto& lod = it->second;
            lod.distance = scalar(level);
            lod.first_draw = model.draws.size();
            draws.read(mesh, at, limit, model.draws, model.indices);
            lod.draw_count = model.draws.size() - lod.first_draw;
        }
        model.lods.push_back(it->second);
    }
    require(model.lods.front().draw_count == first_draws && draws.indices.eof() && draws.vertices <= 2000000,
            "Unexpected draw, vertex or index count.");
    read_planes(model, mesh, g, draws.vertices);
    return model;
}

std::vector<Position> skin_positions(const LegacySkinnedModel& model, std::span<const BoneMatrix> global_pose)
{
    require(global_pose.size() == model.bones.size() && model.skin.size() == model.positions.size(),
            "Skin and pose dimensions disagree.");
    std::vector<BoneMatrix> palette;
    for (const auto joint : model.palette)
    {
        require(joint < global_pose.size(), "Pose index out of bounds.");
        palette.push_back(multiply(model.bones[joint].inverse_bind, global_pose[joint]));
    }
    std::vector<Position> result(model.positions.size());
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        const auto& p = model.positions[i];
        const auto& skin = model.skin[i];
        for (unsigned j = 0; j < 8; ++j)
        {
            if (!skin.weights[j]) continue;
            const auto& m = palette.at(skin.palette_indices[j]);
            for (unsigned k = 0; k < 3; ++k)
                result[i][k] += (skin.weights[j] / 255.f) *
                    (p[0] * m[k] + p[1] * m[k+4] + p[2] * m[k+8] + m[k+12]);
        }
        for (const auto value : result[i]) require(std::isfinite(value), "Nonfinite skinned position.");
    }
    return result;
}
} // namespace reclone::render
