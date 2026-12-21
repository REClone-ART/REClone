#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reclone::resource
{
struct RtShaderPayload
{
    enum class Kind { dxbc, signature, spirv };
    Kind kind;
    std::size_t offset, size;
    std::uint32_t chunks = 0; // DXBC only.
    std::optional<unsigned> execution_model; // SPIR-V only.
    std::string entry_point;
    std::size_t instructions = 0;
};

struct RtShaderResource
{
    std::string name;
    std::uint32_t name_hash; // Stored value, not recalculated.
};

struct RtShaderTable
{
    std::size_t offset, stride;
    std::vector<RtShaderResource> entries;
};

struct RtShaderRow
{
    // Signature, vertex, hull, domain, geometry, pixel, compute.
    std::array<std::optional<std::size_t>, 7> payloads;
    // Constant buffer, sampler, shader resource, unordered access, optional resource.
    std::array<std::optional<std::size_t>, 5> tables;
};

struct RtMasterMaterial
{
    std::size_t data_offset;
    std::vector<std::string> programs;
    std::array<std::vector<RtShaderRow>, 5> targets; // Indexed by target then program.
    std::vector<RtShaderPayload> payloads;
    std::vector<RtShaderTable> tables;
};

// Read the five-target RE3 RT MMTR.2109101635 subset. Payload offsets are file-relative.
// Performs structural checks only. No shader code is executed or retained.
[[nodiscard]] RtMasterMaterial read_re3_rt_mmtr(std::span<const std::byte> file);
} // namespace reclone::resource
