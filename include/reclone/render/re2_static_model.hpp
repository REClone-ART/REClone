#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reclone::render
{
using Position = std::array<float, 3>;

struct StaticDraw
{
    std::uint8_t group;
    std::uint16_t material_slot;
    std::uint32_t first_index;
    std::uint32_t index_count;
    std::uint32_t base_vertex;
    std::uint32_t vertex_count;
};

struct StaticMaterial
{
    std::uint32_t mdf_index;
    std::string name;
    std::string master;
    std::map<std::string, std::string> textures;
    std::map<std::string, std::vector<float>> parameters;
};

struct Re2StaticModel
{
    std::vector<Position> positions;
    // Local to each draw. First indices exclude any source alignment words.
    std::vector<std::uint16_t> indices;
    std::vector<StaticDraw> draws;
    std::vector<StaticMaterial> materials; // In mesh slot order.
    Position minimum;
    Position maximum;
};

// Strict subset of RE2 MESH.1808312334 and MDF2.10. One LOD, planar position,
// packed normal/tangent and two UV streams, 16-bit triangle indices. Reads
// positions, topology and material bindings. Never opens referenced paths.
[[nodiscard]] Re2StaticModel read_re2_static_model(std::span<const std::byte> mesh,
                                                   std::span<const std::byte> mdf);
} // namespace reclone::render
