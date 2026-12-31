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
struct Sf6SamplerIndex
{
    std::uint32_t word_byte_offset;
    std::size_t extract_bit;
    std::optional<std::size_t> index_add_bit;
};

struct Sf6SamplerBinding
{
    struct Heap
    {
        bool comparison;
        // A literal unsigned index, or null when material_index supplies the index.
        std::optional<std::uint32_t> index;
    };

    std::size_t create_bit, annotation_bit;
    std::array<std::uint32_t, 2> properties;
    // The register range is meaningful only for a finite binding (heap absent).
    std::uint32_t space, lower, upper;
    bool non_uniform;
    std::optional<std::uint32_t> register_index{};
    // A verified word can index either a finite array or the sampler heap.
    std::optional<Sf6SamplerIndex> material_index{};
    std::optional<Heap> heap{};
};

struct Sf6SampleInput
{
    enum class Operand { Coordinate, Lod, Bias, Clamp, Ddx, Ddy, CompareValue };
    // A direct i32 -> f32 reinterpretation of a proven material word.
    // Zero-based component of the coordinate, ddx or ddy vector, if applicable.
    std::optional<std::uint32_t> coordinate;
    std::uint32_t word_byte_offset;
    std::size_t extract_bit, bitcast_bit;
    Operand operand;
};

struct Sf6SampleLevel
{
    Sf6SamplerBinding sampler;
    // Only active operands. Empty optionals are dynamic float operands.
    std::vector<std::optional<std::uint32_t>> coordinate_bits;
    std::vector<std::int32_t> offsets;
    std::optional<std::uint32_t> lod_bits;
    std::vector<Sf6SampleInput> material_inputs{};
    // Present only when an attributed CalculateLOD directly supplies the mip.
    std::optional<std::size_t> lod_query_bit{};
};

struct Sf6Sample
{
    Sf6SamplerBinding sampler;
    std::vector<std::optional<std::uint32_t>> coordinate_bits;
    std::vector<std::int32_t> offsets;
    // SampleCmpLevelZero has no clamp operand. For the other operations,
    // undef omits the clamp and a dynamic clamp is present without literal bits.
    bool clamp_present;
    std::optional<std::uint32_t> clamp_bits;
    std::vector<Sf6SampleInput> material_inputs{};
    // Only Kind::SampleBias has a bias. Empty for a dynamic bias.
    std::optional<std::uint32_t> bias_bits{};
    // Only Kind::SampleGrad has gradients. Both vectors contain the active
    // spatial components in order, with an empty optional for each dynamic value.
    std::vector<std::optional<std::uint32_t>> ddx_bits{}, ddy_bits{};
    // Both comparison operations require a value. Empty bits denote a dynamic input.
    std::optional<std::uint32_t> compare_value_bits{};
};

// A gather offset can consume an extracted integer directly, without a bitcast.
struct Sf6GatherOffsetInput
{
    std::uint32_t component, word_byte_offset;
    std::size_t extract_bit;
};

struct Sf6Gather
{
    Sf6SamplerBinding sampler;
    std::vector<std::optional<std::uint32_t>> coordinate_bits;
    std::uint32_t channel; // Encoded selector 0..3, independent of the SRV component count.
    // Only TextureGatherCmp has a reference. Empty bits denote a dynamic reference.
    std::optional<std::uint32_t> compare_value_bits;
    std::vector<Sf6SampleInput> material_inputs;
    // Absent, or two signed operands. Each dynamic component has no literal.
    std::vector<std::optional<std::int32_t>> offsets{};
    std::vector<Sf6GatherOffsetInput> offset_inputs{};
};

// A direct status extraction and its CheckAccessFullyMapped consumer.
// Both positions are MMTR-relative bits. No runtime result is implied.
struct Sf6AccessCheck
{
    std::size_t extract_bit, check_bit;
};

struct Sf6LodQuery
{
    Sf6SamplerBinding sampler;
    // Active spatial coordinates only. An array slice is never part of a query.
    std::vector<std::optional<std::uint32_t>> coordinate_bits;
    bool clamped; // Requested mode. The scalar LOD result is unknown.
    std::vector<Sf6SampleInput> material_inputs;
};

struct Sf6Operation
{
    enum class Kind
    {
        TextureLoad, RawBufferLoad, GetDimensions, SampleLevel, Sample, SampleBias,
        SampleGrad, SampleCmp, SampleCmpLevelZero, TextureGather, TextureGatherCmp, CalculateLOD
    };
    Kind kind;
    std::size_t bit_offset;
    std::optional<Sf6SampleLevel> sample_level{};
    // Sample, SampleBias, SampleGrad and the two SampleCmp variants.
    // The kind alone identifies the fixed level-zero request.
    std::optional<Sf6Sample> sample{};
    std::optional<Sf6Gather> gather{};
    std::vector<Sf6AccessCheck> access_checks{};
    std::optional<Sf6LodQuery> lod_query{};
};

struct Sf6HeapHandle
{
    std::size_t create_bit, annotation_bit;
    std::array<std::uint32_t, 2> properties;
    std::uint8_t srv_type; // Projected MMTR type. The original DXIL kind is in properties[0].
    bool matches_slot;
    std::vector<Sf6Operation> operations;
    // Literal createHandleFromHeap operand when requested and declared.
    // Finite arrays keep their own flag on Sf6BoundArray.
    std::optional<bool> non_uniform{};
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

struct Sf6TraceOptions
{
    bool sampler_heap{}; // Also follow verified SamplerDescriptorHeap operands.
    bool resource_heap{}; // Report the nonuniform operand on verified resource heap handles.
};

// Supply the same inspected MMTR bytes, one of its programs and the direct
// or single-level comparison for that member. Static PS 6.6 evidence only.
[[nodiscard]] Sf6DxilTrace trace_sf6_dxil(std::span<const std::byte> file,
                                          const resource::Sf6Program& program,
                                          const Sf6Comparison& comparison);
[[nodiscard]] Sf6DxilTrace trace_sf6_dxil(std::span<const std::byte> file,
                                          const resource::Sf6Program& program,
                                          const Sf6Comparison& comparison, Sf6TraceOptions options);
} // namespace reclone::render
