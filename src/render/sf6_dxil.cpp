#include "reclone/render/sf6_dxil.hpp"
#include "../resource/dxil_module.hpp"

#include <algorithm>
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
    const bool array = handle.srv_type >= 5;
    const unsigned dimensions = array ? handle.srv_type - 4u : handle.srv_type;
    const unsigned coordinates = dimensions + (array ? 1u : 0u);
    const unsigned offsets = defined(5) ? dimensions : 0u;
    for (unsigned i = 0; i < 3; ++i)
    {
        if (defined(i + 2) != (i < coordinates) || defined(i + 5) != (i < offsets)) return false;
        if (i >= offsets) continue;
        // PS 6.6 allows only constant signed four-bit texel offsets.
        const auto offset = shader.integer(call.args[i + 5]);
        if (!offset || (*offset > 7 && *offset < 0xfffffff8u)) return false;
    }
    return true;
}

struct HandleSource
{
    std::size_t word;
    const Binding* array{};
    bool non_uniform{};
    std::optional<std::size_t> add_bit{};
};

std::optional<HandleSource> handle_source(const PixelShader& shader, const Value& create, std::size_t base)
{
    if (create.op == Op::Heap)
    {
        if (shader.integer(create.args[1]) != 0 || !shader.integer(create.args[2])) return {};
        return HandleSource{create.args[0]};
    }
    if (create.op != Op::Binding) return {};
    const auto range = create.args[0];
    const auto lower = shader.field(range, 0), upper = shader.field(range, 1);
    const auto non_uniform = shader.integer(create.args[2]);
    if (shader.field(range, 3) != 0 || !non_uniform || upper <= lower || upper == UINT32_MAX) return {};
    const auto key = std::pair{shader.field(range, 2), lower};
    const auto& ranges = shader.srvs;
    const auto it = std::lower_bound(ranges.begin(), ranges.end(), key,
                                     [](const Binding& b, auto k) { return b.key() < k; });
    if (it == ranges.end() || it->key() != key || it->upper() != upper || !it->array_details) return {};

    // createHandleFromBinding indexes absolute registers. DXC can emit
    // an explicit add of zero. Do not follow other index arithmetic.
    HandleSource source{create.args[1], &*it, *non_uniform != 0};
    const auto& index = shader.values[source.word];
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

struct HandleLocation
{
    std::size_t word, index;
    bool bound;
};

using Index = std::map<std::size_t, std::size_t>;

void follow(const PixelShader& shader, const Sf6Comparison& report, Sf6DxilTrace& trace)
{
    Index slots, words;
    for (std::size_t i = 0; i < report.descriptors.size(); ++i)
        require(slots.emplace(report.descriptors[i].byte_offset, i).second, "Duplicate SF6 descriptor offset.");
    std::map<std::size_t, HandleLocation> handles;
    const auto base = trace.payload_offset * 8;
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
            const auto word = words.find(source->word);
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
                                             source->add_bit, std::move(handle)});
            }
            else
            {
                handles.emplace(id, HandleLocation{word->second, read.handles.size(), false});
                read.handles.push_back(std::move(handle));
            }
        }
        else if (value.op == Op::TextureLoadF32 || value.op == Op::TextureLoadI32 ||
                 value.op == Op::RawLoad || value.op == Op::Dimensions)
        {
            const auto found = handles.find(value.args[0]);
            if (found == handles.end()) continue;
            const auto [word, index, bound] = found->second;
            auto& read = trace.reads[word];
            auto& handle = bound ? read.bound_arrays[index].handle : read.handles[index];
            if (!consumes(shader, handle, value)) continue;
            using Kind = Sf6Operation::Kind;
            const auto kind = value.op == Op::Dimensions ? Kind::GetDimensions :
                              value.op == Op::RawLoad ? Kind::RawBufferLoad : Kind::TextureLoad;
            handle.operations.push_back({kind, base + value.bit_offset});
        }
    }
}
} // namespace

Sf6DxilTrace trace_sf6_dxil(std::span<const std::byte> file, const resource::Sf6Program& program,
                            const Sf6Comparison& comparison)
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
    if (trace.arena_register && trace.input_id) follow(shader, comparison, trace);
    return trace;
}
} // namespace reclone::render
