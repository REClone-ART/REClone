#pragma once

#include "reclone/render/re2_static_model.hpp"

#include <optional>

namespace reclone::render
{
// Row-major matrices, row vectors, translation in elements 12..14.
using BoneMatrix = std::array<float, 16>;

struct LegacyBone
{
    std::string name;
    std::int16_t parent;
    BoneMatrix local, global, inverse_bind;
};

struct LegacySkin
{
    std::array<std::uint8_t, 8> palette_indices;
    std::array<std::uint8_t, 8> weights; // Effective UNORM8 weights, sum 255. Ignore zero-weight indices.
};

struct LegacyLod
{
    float distance;
    std::size_t first_draw;
    std::size_t draw_count;
};

struct MeshBox
{
    Position minimum, maximum;
};

struct SkinnedBounds
{
    Position center;
    float radius;
    MeshBox model;
    std::vector<MeshBox> palette_boxes; // Source order, without transforming into world space.
};

struct SkinnedModel
{
    std::vector<LegacyBone> bones;
    std::vector<std::uint16_t> palette;
    std::vector<LegacySkin> skin;
    std::vector<Position> positions;
    std::vector<StaticVertexAttributes> attributes;
    bool has_uv1;
    std::vector<std::string> material_names;
    std::vector<std::uint16_t> indices;
    std::vector<StaticDraw> draws;
    std::vector<LegacyLod> lods; // Several slots can select the same range of draws.
    bool implicit_last_weight = false; // RT stores seven weights and a zero tail in this subset.
    std::optional<SkinnedBounds> bounds; // Present for the supported RT layout.
};

using LegacySkinnedModel = SkinnedModel;

// The file suffix selects the layout. RT support covers the single-LOD,
// two-UV RE3 .2109108288 subset with inline geometry and palette bounds.
[[nodiscard]] SkinnedModel read_skinned_model(
    std::span<const std::byte> file, std::uint32_t version);

// The two legacy suffixes share an internal version. Supply the actual file suffix.
[[nodiscard]] LegacySkinnedModel read_legacy_skinned_model(
    std::span<const std::byte> file, std::uint32_t version);

// CPU linear blend skinning in model space. The caller supplies one global matrix per bone.
[[nodiscard]] std::vector<Position> skin_positions(
    const LegacySkinnedModel& model, std::span<const BoneMatrix> global_pose);
} // namespace reclone::render
