#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reclone::resource::dxil
{
// Internal representation of one straight-line DXIL entry. Operands are
// value IDs. For dx.op calls, args starts AFTER the checked opcode.
enum class Op
{
    Other, Function, Undefined, Zero, Integer, Float, Aggregate, LogicalShiftRight, Add, Bitcast,
    Extract, LoadInput, Binding, Annotate, Heap, RawLoad, TextureLoadF32, TextureLoadI32, Dimensions,
    SampleLevel, Sample, SampleBias, SampleGrad, SampleCmp, SampleCmpLevelZero,
    GatherF32, GatherI32, GatherCmpF32, GatherCmpI32, CheckAccessFullyMapped, CalculateLOD
};

struct Value
{
    Op op;
    std::size_t type;
    std::size_t bit_offset;
    std::uint64_t number{};
    std::vector<std::size_t> args{};
};

struct BindingRange
{
    std::uint32_t space, lower, count;

    [[nodiscard]] auto key() const { return std::pair{space, lower}; }
    [[nodiscard]] std::uint32_t upper() const
    {
        return count == UINT32_MAX ? UINT32_MAX : lower + (count - 1);
    }
};

struct Binding : BindingRange
{
    std::uint32_t kind, stride;
    std::string name;
    // Expected second annotation word for a finite, typed SRV array.
    // A read-only raw array has a present value of zero.
    std::optional<std::uint32_t> array_details{};
    bool four_word_element{};
};

enum class SamplerMode { Unsupported, Ordinary, Comparison };

struct SamplerBinding : BindingRange
{
    SamplerMode mode;
};

struct Input
{
    std::uint32_t id, row;
    std::string semantic;
};

struct PixelShader
{
    std::size_t bitcode_offset{};
    std::vector<Value> values;
    std::vector<Binding> srvs;
    std::vector<SamplerBinding> samplers;
    std::vector<Input> inputs;
    // These are independent encodings. Zero also covers absent or ambiguous evidence.
    std::uint64_t feature_info{}, entry_flags{};

    [[nodiscard]] bool declares_sampler_heap() const;
    [[nodiscard]] bool declares_resource_heap() const;
    [[nodiscard]] std::optional<std::uint32_t> integer(std::size_t id) const;
    [[nodiscard]] std::uint32_t field(std::size_t id, std::size_t index) const;
};

[[nodiscard]] PixelShader read_pixel_shader(std::span<const std::byte> payload);
} // namespace reclone::resource::dxil
