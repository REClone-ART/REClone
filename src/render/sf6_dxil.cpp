#include "reclone/render/sf6_dxil.hpp"
#include "../resource/dxil_module.hpp"

#include <algorithm>
#include <bit>
#include <map>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace reclone::render
{
namespace
{
using namespace resource::dxil;

void require(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

std::optional<std::uint8_t> arena_register(const resource::Sf6Program& program, const PixelShader& shader)
{
    std::optional<std::uint8_t> slot;
    std::array<unsigned, 256> occupied{};
    for (const auto& d : program.declarations)
    {
        if (d.kind != resource::Sf6ResourceKind::ShaderResource || !(d.stage_mask & 0x10)) continue;
        ++occupied[d.slots[4]];
        if (d.name != "BindlessBuffer") continue;
        require(!slot && d.type == 0x80, "Ambiguous or invalid MMTR pixel buffer declaration.");
        slot = d.slots[4];
    }
    if (!slot) return {};
    require(occupied[*slot] == 1, "Ambiguous MMTR pixel SRV register.");

    // Stripped DXIL can have an empty name. The selected program supplies
    // the name, while its DXIL must independently confirm the SRV layout.
    const Binding* found = nullptr;
    for (const auto& srv : shader.srvs)
    {
        if (srv.space || srv.lower > *slot || *slot - srv.lower >= srv.count) continue;
        found = &srv;
        break;
    }
    if (!found || found->count != 1 || found->kind != 12 || found->stride != 16 || !found->four_word_element ||
        (!found->name.empty() && found->name != "BindlessBuffer")) return {};
    return slot;
}

bool material_handle(std::string_view semantic)
{
    constexpr std::string_view expected = "materialhandle";
    if (semantic.size() != expected.size()) return false;
    for (std::size_t i = 0; i < semantic.size(); ++i)
    {
        const auto c = semantic[i];
        if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != expected[i]) return false;
    }
    return true;
}

bool valid_mask(std::optional<std::uint32_t> mask)
{
    return mask == 1 || mask == 3 || mask == 7 || mask == 15;
}

bool arena_handle(const PixelShader& shader, const Value& annotation, std::uint8_t slot)
{
    if (annotation.op != Op::Annotate) return false;
    const auto& binding = shader.values[annotation.args[0]];
    if (binding.op != Op::Binding || shader.integer(binding.args[1]) != slot ||
        shader.integer(binding.args[2]) != 0) return false;
    const auto range = binding.args[0];
    if (shader.field(range, 0) != slot || shader.field(range, 1) != slot ||
        shader.field(range, 2) != 0 || shader.field(range, 3) != 0) return false;
    const auto flags = shader.field(annotation.args[1], 0);
    return (flags == 12 || flags == 524 || flags == 780) && shader.field(annotation.args[1], 1) == 16;
}

// Accept precisely (MATERIALHANDLE0 >> 4) + constant, including a zero
// displacement. Do not follow casts, arithmetic on a heap index or other
// inputs with the same physical signature register.
std::optional<std::uint32_t> word_offset(const PixelShader& shader, const Sf6DxilTrace& trace,
                                         const Value& load, std::uint32_t lane)
{
    if (load.op != Op::RawLoad || !arena_handle(shader, shader.values[load.args[0]], *trace.arena_register))
        return {};
    const auto mask = shader.integer(load.args[3]);
    const auto offset = shader.integer(load.args[2]);
    if (!valid_mask(mask) ||
        !(*mask & (1u << lane)) || shader.integer(load.args[4]) != 4 ||
        !offset || *offset % 4 || *offset > 12 || (*mask << (*offset / 4)) > 15) return {};

    auto index = load.args[1];
    std::uint32_t delta{};
    const auto& row = shader.values[index];
    if (row.op == Op::Add)
    {
        const auto constant = shader.integer(row.args[1]);
        if (!constant || *constant > UINT32_MAX / 16) return {};
        delta = *constant;
        index = row.args[0];
    }
    const auto& shift = shader.values[index];
    if (shift.op != Op::LogicalShiftRight || shader.integer(shift.args[1]) != 4) return {};
    const auto& input = shader.values[shift.args[0]];
    if (input.op != Op::LoadInput || shader.integer(input.args[0]) != trace.input_id ||
        shader.integer(input.args[1]) != trace.input_row || shader.integer(input.args[2]) != 0 ||
        shader.values[input.args[3]].op != Op::Undefined) return {};
    return delta * 16 + *offset + lane * 4;
}

std::optional<std::uint8_t> srv_type(std::uint32_t kind, std::uint32_t details)
{
    if (kind == 11 && !details) return 0x80;
    const auto component = details & 0xff;
    const auto count = details >> 8;
    if ((component != 4 && component != 5 && component != 9) || !count || count > 4) return {};
    // Full comparison excludes UAV/ROV flags, counters and reserved bits.
    switch (kind)
    {
    case 1: return 1;
    case 2: return 2;
    case 4: return 3;
    case 5: return 4;
    case 6: return 5;
    case 7: return 6;
    default: return {};
    }
}

// The supported sample and load instructions use signed four-bit offsets.
// Gathers have a separate two-operand layout and accept dynamic values.
std::optional<std::int32_t> texel_offset(const PixelShader& shader, std::size_t id)
{
    const auto value = shader.integer(id);
    if (!value) return {};
    const auto offset = static_cast<std::int32_t>(*value);
    if (offset < -8 || offset > 7) return {};
    return offset;
}

struct TextureShape
{
    unsigned coordinates, spatial_offsets, spatial_components;
};

// The array slice is absent from both gradients and LOD queries.
// Cube directions have three components even though cubes take no offsets.
TextureShape texture_shape(std::uint8_t type)
{
    if (type == 4) return {3, 0, 3};
    if (type >= 5) return {type - 3u, type - 4u, type - 4u};
    return {type, type, type};
}

// A correctly typed handle can still feed an incompatible instruction.
// Check active operands against the shape before attributing an operation.
bool consumes(const PixelShader& shader, const Sf6ResourceHandle& handle, const Value& call)
{
    const auto defined = [&](std::size_t i) { return shader.values[call.args[i]].op != Op::Undefined; };
    const bool raw = handle.srv_type == 0x80;
    if (call.op == Op::Dimensions) return defined(1) != raw;
    if (call.op == Op::RawLoad)
        return raw && defined(1) && !defined(2) && valid_mask(shader.integer(call.args[3])) &&
               shader.integer(call.args[4]) == 4;

    // SRV textures take a mip. The last coordinate of an array is a slice
    // and does not have its own spatial offset. Cubes have no textureLoad.
    if (raw || handle.srv_type == 4 || !defined(1)) return false;
    const bool floating = (handle.properties[1] & 0xff) == 9;
    if ((call.op == Op::TextureLoadF32) != floating) return false;
    const auto shape = texture_shape(handle.srv_type);
    const unsigned offsets = defined(5) ? shape.spatial_offsets : 0u;
    for (unsigned i = 0; i < 3; ++i)
    {
        if (defined(i + 2) != (i < shape.coordinates) || defined(i + 5) != (i < offsets)) return false;
        if (i < offsets && !texel_offset(shader, call.args[i + 5])) return false;
    }
    return true;
}

template<class T>
const T* bound_range(const PixelShader& shader, const Value& create, std::uint32_t resource_class,
                     const std::vector<T>& ranges)
{
    if (create.op != Op::Binding) return nullptr;
    const auto range = create.args[0];
    const auto lower = shader.field(range, 0), upper = shader.field(range, 1);
    if (shader.field(range, 3) != resource_class || upper < lower || upper == UINT32_MAX) return nullptr;
    const auto key = std::pair{shader.field(range, 2), lower};
    const auto it = std::lower_bound(ranges.begin(), ranges.end(), key,
                                     [](const T& b, auto k) { return b.key() < k; });
    if (it == ranges.end() || it->key() != key || it->upper() != upper) return nullptr;
    return &*it;
}

struct IndexedWord
{
    std::size_t word;
    std::optional<std::size_t> add_bit{};
};

std::optional<IndexedWord> indexed_word(const PixelShader& shader, std::size_t id,
                                        std::uint32_t lower, std::size_t base)
{
    // createHandleFromBinding indexes absolute registers. DXC can emit
    // an explicit add of zero. Do not follow other index arithmetic.
    IndexedWord source{id};
    const auto& index = shader.values[id];
    if (index.op == Op::Add)
    {
        if (shader.integer(index.args[1]) == lower) source.word = index.args[0];
        else if (shader.integer(index.args[0]) == lower) source.word = index.args[1];
        else return {};
        source.add_bit = base + index.bit_offset;
    }
    else if (lower != 0) return {};
    return source;
}

struct HandleSource
{
    IndexedWord index;
    const Binding* array{};
    bool non_uniform{};
};

std::optional<HandleSource> handle_source(const PixelShader& shader, const Value& create, std::size_t base)
{
    if (create.op == Op::Heap)
    {
        const auto non_uniform = shader.integer(create.args[2]);
        if (shader.integer(create.args[1]) != 0 || !non_uniform) return {};
        return HandleSource{{create.args[0]}, nullptr, *non_uniform != 0};
    }
    const auto* srv = bound_range(shader, create, 0, shader.srvs);
    if (!srv || !srv->array_details) return {};
    const auto non_uniform = shader.integer(create.args[2]);
    const auto index = indexed_word(shader, create.args[1], srv->lower, base);
    if (!non_uniform || !index) return {};
    return HandleSource{*index, srv, *non_uniform != 0};
}

struct HandleLocation
{
    std::size_t word, index;
    bool bound;
};

using Index = std::map<std::size_t, std::size_t>;

// Resolve the second operand by its own SSA identity. A single heap creation
// can feed different ordinary and comparison annotations.
std::optional<Sf6SamplerBinding> sampler_binding(const PixelShader& shader, const Value& annotation,
                                                 SamplerMode mode, const Index& words, const Sf6DxilTrace& trace,
                                                 bool allow_heap)
{
    if (annotation.op != Op::Annotate) return {};
    const auto& create = shader.values[annotation.args[0]];
    const auto* sampler = bound_range(shader, create, 3, shader.samplers);
    if (sampler)
    {
        if (sampler->mode != mode) return {};
    }
    else if (!allow_heap || create.op != Op::Heap || shader.integer(create.args[1]) != 1) return {};
    const auto non_uniform = shader.integer(create.args[2]);
    const auto properties = annotation.args[1];
    // DXIL sampler kind 14 uses bit 15 for comparison. Check both words.
    const std::uint32_t expected = mode == SamplerMode::Comparison ? (14u | (1u << 15)) : 14u;
    if (!non_uniform || shader.field(properties, 0) != expected || shader.field(properties, 1) != 0) return {};
    const auto base = trace.payload_offset * 8;
    Sf6SamplerBinding result{base + create.bit_offset, base + annotation.bit_offset, {expected, 0},
                             0, 0, 0, *non_uniform != 0};
    std::optional<IndexedWord> index;
    if (sampler)
    {
        result.space = sampler->space;
        result.lower = sampler->lower;
        result.upper = sampler->upper();
        if (const auto reg = shader.integer(create.args[1]))
        {
            if (*reg < result.lower || *reg > result.upper) return {};
            result.register_index = *reg;
            return result;
        }
        if (sampler->count == 1) return {};
        index = indexed_word(shader, create.args[1], sampler->lower, base);
        if (!index) return {};
    }
    else
    {
        // No register base. Only a literal or the unchanged extraction qualifies.
        result.heap = Sf6SamplerBinding::Heap{mode == SamplerMode::Comparison, shader.integer(create.args[0])};
        if (result.heap->index) return result;
        index = IndexedWord{create.args[0]};
    }
    const auto word = words.find(index->word);
    if (word == words.end()) return {};
    const auto& read = trace.reads[word->second];
    result.material_index = Sf6SamplerIndex{read.byte_offset, read.extract_bit, index->add_bit};
    return result;
}

std::optional<std::uint32_t> float_bits(const Value& value)
{
    if (value.op == Op::Zero) return 0;
    if (value.op == Op::Float) return static_cast<std::uint32_t>(value.number);
    return {};
}

bool is_gather(Op op)
{
    return op == Op::GatherF32 || op == Op::GatherI32 ||
           op == Op::GatherCmpF32 || op == Op::GatherCmpI32;
}

bool uses_sampler(Op op)
{
    return op == Op::Sample || op == Op::SampleBias || op == Op::SampleLevel ||
           op == Op::SampleGrad || op == Op::SampleCmp || op == Op::SampleCmpLevelZero ||
           is_gather(op) || op == Op::CalculateLOD;
}

bool gather_offsets(const PixelShader& shader, const Value& call, unsigned active,
                    const Index& words, const Sf6DxilTrace& trace, Sf6Gather& gather)
{
    for (unsigned i = 0; i < 2; ++i)
    {
        const auto id = call.args[6 + i];
        if ((shader.values[id].op != Op::Undefined) != (i < active)) return false;
        if (i >= active) continue;
        const auto bits = shader.integer(id);
        auto& offset = gather.offsets.emplace_back();
        if (bits) offset = static_cast<std::int32_t>(*bits);
        else if (const auto word = words.find(id); word != words.end())
        {
            const auto& read = trace.reads[word->second];
            gather.offset_inputs.push_back({i, read.byte_offset, read.extract_bit});
        }
    }
    return true;
}

std::optional<Sf6Operation> sampler_operation(const PixelShader& shader, const Sf6ResourceHandle& texture,
                                              const Value& call, const Index& words, const Sf6DxilTrace& trace,
                                              bool allow_heap)
{
    // CalculateLOD returns a float even for signed and unsigned textures.
    // Other operations must match the SRV component type to their overload.
    if (texture.srv_type == 0x80) return {};
    const bool query = call.op == Op::CalculateLOD;
    const bool gather = is_gather(call.op);
    const bool integer = call.op == Op::GatherI32 || call.op == Op::GatherCmpI32;
    const auto component_type = texture.properties[1] & 0xff;
    if (!query && (integer ? (component_type != 4 && component_type != 5) : component_type != 9)) return {};
    // Projected MMTR types for 2D, cube and 2D array respectively.
    if (gather && texture.srv_type != 2 && texture.srv_type != 4 && texture.srv_type != 6) return {};
    const bool level_zero = call.op == Op::SampleCmpLevelZero;
    const bool comparison = call.op == Op::SampleCmp || level_zero ||
                            call.op == Op::GatherCmpF32 || call.op == Op::GatherCmpI32;
    if (comparison && texture.srv_type == 3) return {}; // No Texture3D comparison sampling.
    const auto shape = texture_shape(texture.srv_type);
    const auto& args = call.args;
    const auto& last = shader.values[args.back()];
    if (call.op == Op::SampleLevel && last.op == Op::Undefined) return {};
    const auto mode = comparison ? SamplerMode::Comparison : SamplerMode::Ordinary;
    const auto sampler = sampler_binding(shader, shader.values[args[1]], mode, words, trace, allow_heap);
    if (!sampler) return {};
    using Components = std::vector<std::optional<std::uint32_t>>;
    Components coordinate_bits, ddx_bits, ddy_bits;
    std::vector<Sf6SampleInput> inputs;
    using Operand = Sf6SampleInput::Operand;
    const auto record_input = [&](const Value& value, Operand operand, std::optional<std::uint32_t> component = {})
    {
        if (value.op != Op::Bitcast) return;
        const auto word = words.find(value.args[0]);
        if (word == words.end()) return;
        const auto& read = trace.reads[word->second];
        inputs.push_back({component, read.byte_offset, read.extract_bit,
                          trace.payload_offset * 8 + value.bit_offset, operand});
    };
    const auto read_vector = [&](Operand operand, unsigned start, unsigned width, unsigned active, Components& bits)
    {
        bits.reserve(active);
        for (unsigned i = 0; i < width; ++i)
        {
            const auto& value = shader.values[args[start + i]];
            if ((value.op != Op::Undefined) != (i < active)) return false;
            if (i >= active) continue;
            bits.push_back(float_bits(value));
            record_input(value, operand, i);
        }
        return true;
    };
    using Kind = Sf6Operation::Kind;
    const auto bit = trace.payload_offset * 8 + call.bit_offset;
    if (query)
    {
        // Three spatial slots and an i1 mode. Never read a fourth coordinate
        // or the offset operands of a sample or gather from this shorter call.
        const auto clamped = shader.integer(args[5]);
        if (!clamped || !read_vector(Operand::Coordinate, 2, 3, shape.spatial_components, coordinate_bits))
            return {};
        Sf6Operation result{Kind::CalculateLOD, bit};
        result.lod_query = Sf6LodQuery{*sampler, std::move(coordinate_bits), *clamped != 0, std::move(inputs)};
        return result;
    }

    if (!read_vector(Operand::Coordinate, 2, 4, shape.coordinates, coordinate_bits)) return {};
    const auto offsets = shader.values[args[6]].op == Op::Undefined ? 0u : shape.spatial_offsets;
    std::optional<std::uint32_t> compare_value_bits;
    if (comparison)
    {
        // All comparison calls require a reference at argument 10 (index 9
        // after removing the opcode). Only SampleCmp has a following clamp.
        const auto& value = shader.values[args[9]];
        if (value.op == Op::Undefined) return {};
        compare_value_bits = float_bits(value);
        record_input(value, Operand::CompareValue);
    }
    if (gather)
    {
        // GatherCmp and SampleCmpLevelZero have identical f32 argument
        // types. The third i32 after the coordinates is a channel here.
        const auto channel = shader.integer(args[8]);
        if (!channel || *channel > 3) return {};
        Sf6Gather result{*sampler, std::move(coordinate_bits), *channel, compare_value_bits,
                         std::move(inputs)};
        if (!gather_offsets(shader, call, offsets, words, trace, result)) return {};
        const auto kind = comparison ? Kind::TextureGatherCmp : Kind::TextureGather;
        return Sf6Operation{kind, bit, {}, {}, std::move(result)};
    }

    auto kind = Kind::Sample;
    std::optional<std::uint32_t> bias_bits;
    if (comparison) kind = level_zero ? Kind::SampleCmpLevelZero : Kind::SampleCmp;
    else if (call.op == Op::SampleBias)
    {
        kind = Kind::SampleBias;
        const auto& bias = shader.values[args[9]];
        if (bias.op == Op::Undefined) return {};
        bias_bits = float_bits(bias);
        if (bias_bits)
        {
            // Attribute only a finite literal in the DXIL sample_b interval.
            // Dynamic bias stays unknown. The clamp has no such interval.
            const auto value = std::bit_cast<float>(*bias_bits);
            if (!(value >= -16.0f && value <= 15.99f)) return {};
        }
        record_input(bias, Operand::Bias);
    }
    else if (call.op == Op::SampleGrad)
    {
        kind = Kind::SampleGrad;
        // The opcode is already removed. Each axis occupies three slots,
        // including undef padding, followed by the clamp in args[15].
        if (!read_vector(Operand::Ddx, 9, 3, shape.spatial_components, ddx_bits) ||
            !read_vector(Operand::Ddy, 12, 3, shape.spatial_components, ddy_bits)) return {};
    }
    std::vector<std::int32_t> texel_offsets;
    for (unsigned i = 0; i < 3; ++i)
    {
        const auto id = args[6 + i];
        if (i >= offsets)
        {
            if (shader.values[id].op != Op::Undefined) return {};
            continue;
        }
        const auto offset = texel_offset(shader, id);
        if (!offset) return {};
        texel_offsets.push_back(*offset);
    }

    if (call.op == Op::SampleLevel)
    {
        record_input(last, Operand::Lod);
        return Sf6Operation{Kind::SampleLevel, bit,
                            Sf6SampleLevel{*sampler, std::move(coordinate_bits), std::move(texel_offsets),
                                           float_bits(last), std::move(inputs)}};
    }
    const bool clamp_present = !level_zero && last.op != Op::Undefined;
    if (clamp_present) record_input(last, Operand::Clamp);
    return Sf6Operation{kind, bit, {},
                        Sf6Sample{*sampler, std::move(coordinate_bits), std::move(texel_offsets),
                                  clamp_present, clamp_present ? float_bits(last) : std::nullopt,
                                  std::move(inputs), bias_bits,
                                  std::move(ddx_bits), std::move(ddy_bits), compare_value_bits}};
}

void follow(const PixelShader& shader, const Sf6Comparison& report, Sf6DxilTrace& trace, Sf6TraceOptions options)
{
    const bool sampler_heap = options.sampler_heap && shader.declares_sampler_heap();
    const bool resource_heap = options.resource_heap && shader.declares_resource_heap();
    Index slots, words, lod_queries;
    for (std::size_t i = 0; i < report.descriptors.size(); ++i)
        require(slots.emplace(report.descriptors[i].byte_offset, i).second, "Duplicate SF6 descriptor offset.");
    std::map<std::size_t, HandleLocation> handles;
    const auto base = trace.payload_offset * 8;
    // Checks can follow other calls on the very same handle. Group by
    // producing SSA value, preserving consumer order even for a shared extract.
    std::map<std::size_t, std::vector<Sf6AccessCheck>> checks;
    for (const auto& value : shader.values)
    {
        if (value.op != Op::CheckAccessFullyMapped) continue;
        const auto& status = shader.values[value.args[0]];
        checks[status.args[0]].push_back({base + status.bit_offset, base + value.bit_offset});
    }
    for (std::size_t id = 0; id < shader.values.size(); ++id)
    {
        const auto& value = shader.values[id];
        if (value.op == Op::Extract && value.number < 4)
        {
            const auto& load = shader.values[value.args[0]];
            const auto lane = static_cast<std::uint32_t>(value.number);
            const auto offset = word_offset(shader, trace, load, lane);
            if (!offset) continue;
            Sf6WordRead read{*offset, lane, base + load.bit_offset, base + value.bit_offset, {}, {}};
            if (const auto slot = slots.find(*offset); slot != slots.end()) read.descriptor = slot->second;
            words.emplace(id, trace.reads.size());
            trace.reads.push_back(std::move(read));
        }
        else if (value.op == Op::Annotate)
        {
            const auto& create = shader.values[value.args[0]];
            const auto source = handle_source(shader, create, base);
            if (!source) continue;
            const auto word = words.find(source->index.word);
            if (word == words.end()) continue;
            const auto kind = shader.field(value.args[1], 0), details = shader.field(value.args[1], 1);
            const auto* array = source->array;
            if (array && (kind != array->kind || details != array->array_details)) continue;
            const auto type = srv_type(kind, details);
            if (!type) continue;
            auto& read = trace.reads[word->second];
            bool matches = false;
            if (read.descriptor)
            {
                const auto& d = report.descriptors[*read.descriptor];
                matches = d.gpu_buffer == (*type == 0x80) && (!d.type || *d.type == *type);
            }
            Sf6ResourceHandle handle{base + create.bit_offset, base + value.bit_offset, {kind, details}, *type, matches, {}};
            if (array)
            {
                handles.emplace(id, HandleLocation{word->second, read.bound_arrays.size(), true});
                read.bound_arrays.push_back({array->space, array->lower, array->upper(), source->non_uniform,
                                             source->index.add_bit, std::move(handle)});
            }
            else
            {
                // Missing declarations suppress only the optional evidence.
                if (resource_heap) handle.non_uniform = source->non_uniform;
                handles.emplace(id, HandleLocation{word->second, read.handles.size(), false});
                read.handles.push_back(std::move(handle));
            }
        }
        else if (value.op == Op::TextureLoadF32 || value.op == Op::TextureLoadI32 ||
                 value.op == Op::RawLoad || value.op == Op::Dimensions ||
                 uses_sampler(value.op))
        {
            const auto found = handles.find(value.args[0]);
            if (found == handles.end()) continue;
            const auto [word, index, bound] = found->second;
            auto& read = trace.reads[word];
            auto& handle = bound ? read.bound_arrays[index].handle : read.handles[index];
            using Kind = Sf6Operation::Kind;
            if (uses_sampler(value.op))
            {
                // A heap sampler paired with a heap texture needs evidence for
                // both heaps. A bound texture needs only the sampler flag.
                const bool allow_heap = sampler_heap && (bound || shader.declares_resource_heap());
                auto op = sampler_operation(shader, handle, value, words, trace, allow_heap);
                if (!op) continue;
                // Link only a direct use of an already attributed query. A
                // different query on the same handle can be closer in the stream.
                if (op->lod_query)
                    lod_queries.emplace(id, op->bit_offset);
                else if (op->sample_level)
                {
                    if (const auto source = lod_queries.find(value.args.back()); source != lod_queries.end())
                        op->sample_level->lod_query_bit = source->second;
                }
                handle.operations.push_back(std::move(*op));
            }
            else
            {
                if (!consumes(shader, handle, value)) continue;
                const auto kind = value.op == Op::Dimensions ? Kind::GetDimensions :
                                  value.op == Op::RawLoad ? Kind::RawBufferLoad : Kind::TextureLoad;
                handle.operations.push_back({kind, base + value.bit_offset});
            }
            if (const auto it = checks.find(id); it != checks.end())
                handle.operations.back().access_checks = std::move(it->second);
        }
    }
}
} // namespace

Sf6DxilTrace trace_sf6_dxil(std::span<const std::byte> file, const resource::Sf6Program& program,
                            const Sf6Comparison& comparison)
{
    return trace_sf6_dxil(file, program, comparison, {});
}

Sf6DxilTrace trace_sf6_dxil(std::span<const std::byte> file, const resource::Sf6Program& program,
                            const Sf6Comparison& comparison, Sf6TraceOptions options)
{
    const auto& ps = program.payloads[5]; // Input signature, VS, HS, DS, GS, PS, CS.
    require(file.size() <= resource::sf6_mmtr_limit && ps.size && ps.offset <= file.size() &&
            ps.size <= file.size() - ps.offset, "Missing or invalid SF6 pixel shader payload.");
    const auto shader = resource::dxil::read_pixel_shader(file.subspan(ps.offset, ps.size));
    Sf6DxilTrace trace{ps.offset, ps.offset + shader.bitcode_offset, arena_register(program, shader), {}, {}, {}};
    for (const auto& input : shader.inputs)
        if (material_handle(input.semantic))
        {
            require(!trace.input_id, "Ambiguous DXIL material handle input.");
            trace.input_id = input.id;
            trace.input_row = input.row;
        }
    if (trace.arena_register && trace.input_id) follow(shader, comparison, trace, options);
    return trace;
}
} // namespace reclone::render
