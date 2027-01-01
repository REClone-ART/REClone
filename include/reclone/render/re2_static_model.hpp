#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::render
{
using Position = std::array<float, 3>;

struct StaticVertexAttributes
{
    // XYZ are signed normalized components, without unit-length correction.
    // Keep all source lanes, including normal W and the -128/-127 distinction.
    std::array<std::int8_t, 4> packed_normal;
    std::array<std::int8_t, 4> packed_tangent;
    std::array<float, 3> normal;
    std::array<float, 3> tangent;
    std::array<float, 2> uv0;
    std::array<float, 2> uv1;

    // Bitangent direction is sign * cross(normal, tangent). Zero has no sign.
    [[nodiscard]] int handedness() const noexcept
    {
        return (packed_tangent[3] > 0) - (packed_tangent[3] < 0);
    }
};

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
    std::uint32_t name_hash = 0, shader_type = 0, flags = 0; // Stored values, no shader execution.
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
    // One entry per position. Both arrays use draw.base_vertex + local index.
    std::vector<StaticVertexAttributes> attributes;
    bool has_uv1 = true; // Ignore attributes[].uv1 if absent.
};

enum class StaticProfile { Re2Legacy, Re3Legacy, Dmc5Legacy };

struct StaticLayout
{
    StaticProfile profile;
    std::uint32_t mesh, mdf;
    std::string_view game;
};

// Use the same suffix pair for CLI filename checks and native dispatch.
[[nodiscard]] const StaticLayout& static_layout(StaticProfile profile);

// Require both physical suffixes. The shared internal mesh version alone is ambiguous.
[[nodiscard]] StaticProfile static_profile(std::uint32_t mesh_suffix, std::uint32_t mdf_suffix);

// Rewrite only draw-local words on a private copy. Index counts and draw boundaries
// are fixed. Pass the original decoded indices for a byte-identical no-op.
[[nodiscard]] std::vector<std::byte> write_dmc5_static_indices(
    std::span<const std::byte> mesh, std::uint32_t mesh_suffix,
    std::span<const std::byte> mdf, std::uint32_t mdf_suffix,
    std::span<const std::uint16_t> indices);

// File-order inspection. RE3 legacy MDF2.13 also admits a single named row
// with no descriptors or values. It cannot be edited or bound to a mesh.
[[nodiscard]] std::vector<StaticMaterial> read_legacy_materials(
    std::span<const std::byte> mdf, StaticProfile profile);

// The caller supplies both the physical suffix and the game profile. MDF2.10
// is shared by RE2 and DMC5. MDF2.13 editing is restricted to legacy RE3.
// Exact names and a zero-based component select one finite binary32 value.
// Reject aliased storage. Reparse the result and preserve every other byte.
[[nodiscard]] std::vector<std::byte> write_legacy_mdf2_parameter(
    std::span<const std::byte> mdf, std::uint32_t mdf_suffix, StaticProfile profile,
    std::string_view material, std::string_view property, std::uint32_t component, float value);

// Convenience entry point for RE3 legacy MDF2.13 only.
[[nodiscard]] std::vector<std::byte> write_re3_mdf2_parameter(
    std::span<const std::byte> mdf, std::uint32_t mdf_suffix,
    std::string_view material, std::string_view property, std::uint32_t component, float value);

// One static LOD with one or two UV planes. The caller selects the suffix pair.
// DMC5 uses MESH.1808282334 and MDF2.10.
// RE2 uses MESH.1808312334 and MDF2.10, RE3 uses MESH.1902042334 and MDF2.13.
[[nodiscard]] Re2StaticModel read_legacy_static_model(
    std::span<const std::byte> mesh, std::span<const std::byte> mdf, StaticProfile profile);

// MDF2.21 with empty GPBF tables. Supply mesh slots to require an exact,
// one-to-one name match and return rows in mesh order. Otherwise use file order.
[[nodiscard]] std::vector<StaticMaterial> read_re3_rt_materials(
    std::span<const std::byte> mdf, std::span<const std::string> mesh_slots = {});

// RE3 RT MDF2.21 with empty GPBF directories. The target uses the exact
// material and property names, independently of any mesh slot reordering.
[[nodiscard]] std::vector<std::byte> write_re3_rt_mdf2_parameter(
    std::span<const std::byte> mdf, std::uint32_t mdf_suffix,
    std::string_view material, std::string_view property, std::uint32_t component, float value);

// Separate RE2 RT inspection profile. A shared suffix cannot identify the game.
[[nodiscard]] std::vector<StaticMaterial> read_re2_rt_materials(std::span<const std::byte> mdf);

// MDF2.10 rows in file order. Texture and render-target names are references only.
[[nodiscard]] std::vector<StaticMaterial> read_re2_materials(std::span<const std::byte> mdf);

// Strict subset of RE2 MESH.1808312334 and MDF2.10. One LOD, planar position,
// packed normal/tangent and one or two UV streams, 16-bit triangle indices.
// Reads all declared vertex planes and material bindings. Never opens referenced paths.
[[nodiscard]] Re2StaticModel read_re2_static_model(std::span<const std::byte> mesh,
                                                   std::span<const std::byte> mdf);
} // namespace reclone::render
