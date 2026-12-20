#pragma once

#include "reclone/render/re2_static_model.hpp"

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
    std::array<std::uint8_t, 8> weights; // Unsigned normalized, sum 255. Ignore zero-weight indices.
};

struct LegacyLod
{
    float distance;
    std::size_t first_draw;
    std::size_t draw_count;
};

struct LegacySkinnedModel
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
};

// The two legacy suffixes share an internal version. Supply the actual file suffix.
[[nodiscard]] LegacySkinnedModel read_legacy_skinned_model(
    std::span<const std::byte> file, std::uint32_t version);

// CPU linear blend skinning in model space. The caller supplies one global matrix per bone.
[[nodiscard]] std::vector<Position> skin_positions(
    const LegacySkinnedModel& model, std::span<const BoneMatrix> global_pose);
} // namespace reclone::render
