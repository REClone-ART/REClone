#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reclone::resource
{
// Offsets are absolute file bytes except byte_offset within a constant buffer.
struct Sf6Variable
{
    std::size_t offset, name_offset;
    std::string name;
    std::uint32_t name_hash;
    std::uint16_t byte_offset, raw_size;
    std::uint32_t byte_size; // 65536 when the encoded size is zero.
};

enum class Sf6ResourceKind { ConstantBuffer, Sampler, ShaderResource, UnorderedAccess };

struct Sf6Declaration
{
    Sf6ResourceKind kind;
    std::size_t binding_offset, metadata_offset, name_offset;
    std::string name;
    std::uint32_t name_hash;
    std::array<std::uint8_t, 6> slots; // VS, HS, DS, GS, PS, CS. Keep inactive bytes.
    std::uint8_t stage_mask, type;
    std::uint32_t byte_size{}; // Constant buffers only.
    std::size_t variables_offset{};
    std::vector<Sf6Variable> variables;
};

struct Sf6Block
{
    std::size_t offset{}, size{}; // Excludes the trailing cache key.
    std::uint64_t cache_key{};   // Opaque. No payload execution or authentication.
};

struct Sf6Program
{
    std::size_t offset, name_offset;
    std::string name;
    std::uint8_t requirements;
    std::uint16_t topology;
    std::array<std::uint16_t, 3> group_size;
    std::uint32_t stage_bindings;
    std::array<std::array<std::uint8_t, 6>, 5> stage_counts;
    std::array<Sf6Block, 7> payloads; // Input signature followed by the six stages.
    std::array<Sf6Block, 4> states;   // Input layout, rasterizer, blend, depth.
    std::size_t compact_offset{};
    std::vector<std::uint32_t> compact;
    std::vector<Sf6Declaration> declarations;
};

struct Sf6MasterMaterial
{
    std::uint32_t suffix;
    std::size_t size, shader_offset;
    std::array<std::vector<Sf6Program>, 3> targets;
};

inline constexpr std::size_t sf6_mmtr_limit = 32u << 20;
[[nodiscard]] constexpr bool sf6_mmtr_version(std::uint32_t suffix) noexcept
{
    return suffix == 221102761 || suffix == 250109895;
}

// Inspect the SF6 REasy three-target layout. The external version cannot
// be inferred from the SDF header. Bytecode and fixed state bodies are opaque.
[[nodiscard]] Sf6MasterMaterial inspect_sf6_mmtr(std::span<const std::byte> file, std::uint32_t suffix);
} // namespace reclone::resource
