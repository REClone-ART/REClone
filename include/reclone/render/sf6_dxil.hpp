#pragma once

#include "reclone/render/mmtrs.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace reclone::render
{
// Bit positions identify instruction records relative to the MMTR file.
// A size query is distinct from a texel or byte-address load.
struct Sf6Operation
{
    enum class Kind { TextureLoad, RawBufferLoad, GetDimensions };
    Kind kind;
    std::size_t bit_offset;
};

struct Sf6HeapHandle
{
    std::size_t create_bit, annotation_bit;
    std::array<std::uint32_t, 2> properties;
    std::uint8_t srv_type; // Projected MMTR type. The original DXIL kind is in properties[0].
    bool matches_slot;
    std::vector<Sf6Operation> operations;
};

// Keep the original public struct tag available to forward declarations.
using Sf6ResourceHandle = Sf6HeapHandle;

struct Sf6BoundArray
{
    // Inclusive DXIL SRV register range. The runtime element is unknown.
    std::uint32_t space, lower, upper;
    bool non_uniform;
    std::optional<std::size_t> index_add_bit;
    Sf6ResourceHandle handle;
};

struct Sf6WordRead
{
    std::uint32_t byte_offset, lane;
    std::size_t load_bit, extract_bit;
    // Index in Sf6Comparison::descriptors, distinct from the original MDF
    // texture or GPBF ordinal. A word can have no corresponding slot.
    std::optional<std::size_t> descriptor;
    std::vector<Sf6HeapHandle> handles;
    std::vector<Sf6BoundArray> bound_arrays{};
};

struct Sf6DxilTrace
{
    std::size_t payload_offset, bitcode_offset;
    std::optional<std::uint8_t> arena_register;
    std::optional<std::uint32_t> input_id, input_row;
    std::vector<Sf6WordRead> reads;
};

// Supply the same inspected MMTR bytes, one of its programs and the direct
// or single-level comparison for that member. Static PS 6.6 evidence only.
[[nodiscard]] Sf6DxilTrace trace_sf6_dxil(std::span<const std::byte> file,
                                          const resource::Sf6Program& program,
                                          const Sf6Comparison& comparison);
} // namespace reclone::render
