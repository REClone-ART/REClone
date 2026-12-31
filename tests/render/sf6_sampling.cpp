#include "reclone/render/sf6_dxil.hpp"

#include <bit>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace
{
using namespace reclone;
using Kind = render::Sf6Operation::Kind;

void check(bool valid)
{
    if (!valid) throw std::logic_error("Unexpected SF6 sampling operands.");
}

// Inspect the public result before the JSON projection chooses which fields to emit.
render::Sf6DxilTrace trace(const std::filesystem::path& path, std::size_t prefix = 0,
                           render::Sf6TraceOptions options = {})
{
    const auto size = std::filesystem::file_size(path);
    check(size > 0 && size <= resource::sf6_mmtr_limit && prefix <= resource::sf6_mmtr_limit - size);
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    std::ifstream input(path, std::ios::binary);
    check(input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size)).good());

    resource::Sf6Program program{};
    program.payloads[5].size = bytes.size();
    program.payloads[5].offset = prefix;
    bytes.insert(bytes.begin(), prefix, std::byte{});
    auto& srv = program.declarations.emplace_back();
    srv.kind = resource::Sf6ResourceKind::ShaderResource;
    srv.name = "BindlessBuffer";
    srv.type = 0x80;
    srv.stage_mask = 0x10;
    srv.slots[4] = 0;
    if (options.sampler_heap || options.resource_heap) return render::trace_sf6_dxil(bytes, program, {}, options);
    return render::trace_sf6_dxil(bytes, program, {});
}

const render::Sf6Sample& level_zero(const render::Sf6Operation& op)
{
    check(op.kind == Kind::SampleCmpLevelZero && !op.sample_level && !op.gather && op.sample.has_value());
    const auto& sample = *op.sample;
    check(!sample.clamp_present && !sample.clamp_bits && !sample.bias_bits);
    return sample;
}

const render::Sf6Gather& gather(const render::Sf6Operation& op, Kind kind, std::uint32_t channel)
{
    check(op.kind == kind && !op.sample && !op.sample_level && op.gather.has_value());
    check(op.gather->channel == channel);
    return *op.gather;
}

void check_gathers()
{
    const auto mixed = trace("gather_pair.dxil");
    const auto& ops = mixed.reads.at(0).bound_arrays.at(0).handle.operations;
    check(ops.size() == 5);
    const auto& plain = gather(ops[0], Kind::TextureGather, 2);
    const auto& cmp = gather(ops[1], Kind::TextureGatherCmp, 1);
    check(plain.sampler.space == 0 && !plain.compare_value_bits);
    check(cmp.sampler.space == 4 && cmp.compare_value_bits == 0u);
    check(level_zero(ops[2]).compare_value_bits == 0u);
    check(!gather(ops[3], Kind::TextureGather, 3).compare_value_bits);
    check(gather(ops[4], Kind::TextureGatherCmp, 0).compare_value_bits ==
          std::bit_cast<std::uint32_t>(32.0f));

    const auto dynamic = trace("gather_dynamic.dxil");
    const auto& calls = dynamic.reads.at(1).bound_arrays.at(0).handle.operations;
    check(calls.size() == 2);
    const auto& first = gather(calls[0], Kind::TextureGatherCmp, 2);
    check(!first.compare_value_bits && first.material_inputs.size() == 2);
    check(first.sampler.material_index.value().word_byte_offset == 24);
    check(first.offsets.size() == 2 && first.offset_inputs.size() == 2);
    for (std::size_t i = 0; i < 2; ++i)
    {
        const auto& source = first.offset_inputs[i];
        const auto& word = dynamic.reads.at(i == 0 ? 0 : 3);
        check(!first.offsets[i] && source.component == i && source.word_byte_offset == word.byte_offset);
        check(source.extract_bit == word.extract_bit && source.extract_bit == first.material_inputs[i].extract_bit);
    }
    const auto& second = gather(calls[1], Kind::TextureGatherCmp, 3);
    check(!second.offsets.at(0) && second.offsets.at(1) == -9 && second.offset_inputs.empty());

    const auto multi = trace("gather_multi.dxil");
    const auto& four = multi.reads.at(0).bound_arrays.at(0).handle.operations;
    check(four.size() == 4);
    const auto& limits = gather(four[1], Kind::TextureGather, 0).offsets;
    check(limits.at(0) == std::numeric_limits<std::int32_t>::min());
    check(limits.at(1) == std::numeric_limits<std::int32_t>::max());
    const auto& last = gather(four[3], Kind::TextureGather, 0);
    check(last.offsets.at(0) == 7 && !last.offsets.at(1));
    check(last.offset_inputs.size() == 1 && last.offset_inputs[0].component == 1 &&
          last.offset_inputs[0].extract_bit == multi.reads.at(0).extract_bit);

    const auto converted = trace("gather_converted.dxil");
    const auto& op = converted.reads.at(1).bound_arrays.at(0).handle.operations.at(0);
    const auto& result = gather(op, Kind::TextureGather, 1);
    check(!result.offsets.at(0) && !result.offsets.at(1) && result.offset_inputs.empty());
}

void check_access_status()
{
    // Positions are relative to the whole MMTR, even for an unaligned payload.
    constexpr std::size_t prefix = 37, base = 8 * prefix;
    const auto mixed = trace("status_mixed.dxil", prefix);
    const auto& loads = mixed.reads.at(0).bound_arrays.at(0).handle.operations;
    check(loads.size() == 3);
    const auto checked_load = [](const render::Sf6Operation& op, std::size_t extract, std::size_t call)
    {
        check(op.kind == Kind::TextureLoad && op.access_checks.size() == 1);
        check(op.access_checks[0].extract_bit == extract && op.access_checks[0].check_bit == call);
    };
    checked_load(loads[0], base + 19851, base + 19879);
    check(loads[1].kind == Kind::TextureLoad && loads[1].access_checks.empty());
    checked_load(loads[2], base + 21017, base + 21045);

    // DXC checks the first gather after all four calls have been emitted.
    const auto multi = trace("status_multi.dxil");
    const auto& four = multi.reads.at(0).bound_arrays.at(0).handle.operations;
    check(four.size() == 4 && four[0].kind == Kind::TextureGather);
    check(four[0].access_checks.size() == 1);
    const auto& status = four[0].access_checks[0];
    check(status.extract_bit == 20745 && status.check_bit == 20773);
    check(four[3].bit_offset < status.extract_bit);
    for (std::size_t i = 1; i < four.size(); ++i)
        check(four[i].access_checks.empty());

    // A check of the source buffer is neither another word nor a texture check.
    const auto arena = trace("status_arena.dxil");
    check(arena.reads.size() == 1 && arena.reads[0].byte_offset == 20);
    const auto& texture = arena.reads[0].bound_arrays.at(0).handle.operations;
    check(texture.size() == 1 && texture[0].kind == Kind::TextureLoad && texture[0].access_checks.empty());
}

void check_lod_queries()
{
    constexpr std::size_t prefix = 19, base = 8 * prefix;
    const auto mixed = trace("lod_mixed.dxil", prefix);
    const auto& ops = mixed.reads.at(0).bound_arrays.at(0).handle.operations;
    // A query on a fixed texture between these calls is unrelated.
    check(ops.size() == 3);
    for (const auto i : {0, 2})
    {
        const auto& op = ops[i];
        check(op.kind == Kind::CalculateLOD && op.bit_offset == base + (i == 0 ? 21457 : 22269));
        check(!op.sample_level && !op.sample && !op.gather && op.access_checks.empty());
        const auto& q = op.lod_query.value();
        check(q.clamped == (i == 0) && q.sampler.space == (i == 0 ? 0u : 4u));
        check(q.coordinate_bits.size() == 2 && q.coordinate_bits[0] == 0u &&
              q.coordinate_bits[1] == std::bit_cast<std::uint32_t>(1.0f));
    }
    // The sample consumes the first query, whose runtime value is unknown.
    check(ops[1].kind == Kind::SampleLevel && !ops[1].lod_query && !ops[1].sample_level.value().lod_bits);
    check(ops[1].sample_level->lod_query_bit == ops[0].bit_offset);
    check(ops[1].access_checks.size() == 1 && ops[1].access_checks[0].check_bit == base + 22087);

    const auto dynamic = trace("lod_dynamic.dxil", prefix);
    const auto& arrays = dynamic.reads.at(1).bound_arrays;
    check(arrays.size() == 2);
    const auto& first = arrays[0].handle.operations.at(0).lod_query.value();
    const auto& second = arrays[1].handle.operations.at(0).lod_query.value();
    check(first.clamped && !second.clamped && first.sampler.material_index.value().word_byte_offset == 24);
    check(first.material_inputs.size() == 2 && second.material_inputs.size() == 1);
    const auto& source = second.material_inputs.front();
    check(source.operand == render::Sf6SampleInput::Operand::Coordinate && source.coordinate == 0u);
    check(source.word_byte_offset == 28 && source.extract_bit == base + 19287 &&
          source.bitcast_bit == base + 19335 && source.bitcast_bit == first.material_inputs[1].bitcast_bit);
    // The other component is arithmetic, so it has no direct word attribution.
    check(!second.coordinate_bits.at(0) && !second.coordinate_bits.at(1));
}

void check_sampler_heap()
{
    // s0, heap[0] and heap[UINT32_MAX] are three distinct sources.
    const auto plain = trace("heap_samp_mixed.dxil");
    const auto& finite = plain.reads.at(0).bound_arrays.at(0).handle.operations;
    check(finite.size() == 1 && finite[0].sample.value().sampler.register_index == 0u);
    constexpr render::Sf6TraceOptions options{.sampler_heap = true};
    const auto mixed = trace("heap_samp_mixed.dxil", 0, options);
    const auto& ops = mixed.reads.at(0).bound_arrays.at(0).handle.operations;
    check(ops.size() == 3 && ops[0].bit_offset == finite[0].bit_offset);
    const auto& reg = ops[0].sample.value().sampler;
    check(!reg.heap && reg.register_index == 0u);
    const auto& ordinary = ops[1].sample.value().sampler;
    check(ordinary.heap.value().index == 0u && !ordinary.heap->comparison);
    check(!ordinary.register_index && !ordinary.material_index);
    const auto& cmp = gather(ops[2], Kind::TextureGatherCmp, 1).sampler;
    check(cmp.heap.value().index == UINT32_MAX && cmp.heap->comparison);
    check(!cmp.register_index && !cmp.material_index && cmp.properties[0] == 32782);

    // The same sampler feeds two texture handles and three consumers.
    constexpr std::size_t prefix = 21, base = prefix * 8;
    const auto dual = trace("heap_samp_dual.dxil", prefix, options);
    const auto& texture = dual.reads.at(0);
    const auto& word = dual.reads.at(1);
    check(texture.byte_offset == 20 && word.byte_offset == 24 && word.handles.empty());
    const auto& calls = texture.handles.at(0).operations;
    check(calls.size() == 2 && calls[0].bit_offset == base + 20589);
    const auto& query = calls[0].lod_query.value();
    const auto& level = calls[1].sample_level.value();
    const auto& sample = texture.bound_arrays.at(0).handle.operations.at(0).sample.value();
    check(!query.clamped && level.lod_query_bit == calls[0].bit_offset && !level.lod_bits);
    check(calls[1].access_checks.at(0).check_bit == base + 20989);
    for (const auto* s : {&query.sampler, &level.sampler, &sample.sampler})
    {
        check(s->create_bit == base + 20395 && s->annotation_bit == base + 20495);
        check(s->non_uniform && !s->register_index && !s->heap.value().index && !s->heap->comparison);
        const auto& input = s->material_index.value();
        check(input.word_byte_offset == word.byte_offset && input.extract_bit == word.extract_bit);
        check(!input.index_add_bit);
    }
}

void check_resource_heap()
{
    using Options = render::Sf6TraceOptions;
    constexpr Options resource{.resource_heap = true};
    constexpr Options both{.sampler_heap = true, .resource_heap = true};
    constexpr std::size_t prefix = 19, base = prefix * 8;
    const auto plain = trace("resource_pair.dxil");
    const auto pair = trace("resource_pair.dxil", prefix, resource);
    const auto& image = pair.reads.at(0).handles.at(0);
    const auto& raw = pair.reads.at(1).handles.at(0);
    check(!plain.reads.at(0).handles.at(0).non_uniform.has_value());
    check(!plain.reads.at(1).handles.at(0).non_uniform.has_value());
    check(image.non_uniform.value() && !raw.non_uniform.value());
    check(image.create_bit == base + 17481 && image.operations.at(0).kind == Kind::TextureLoad);
    check(raw.create_bit == base + 17663 && raw.operations.at(0).kind == Kind::RawBufferLoad);

    // DXC coalesced the shared index. Both annotations use the emitted flag.
    const auto shared = trace("resource_shared.dxil", prefix, resource);
    const auto& handles = shared.reads.at(0).handles;
    check(handles.size() == 2 && handles[0].create_bit == handles[1].create_bit);
    check(handles[0].annotation_bit != handles[1].annotation_bit);
    check(handles[0].non_uniform.value() && handles[1].non_uniform.value());

    const auto dual = trace("resource_dual.dxil", prefix, resource);
    check(dual.reads.at(0).handles.at(0).non_uniform.value());
    check(dual.reads.at(0).handles.at(0).operations.empty());
    const auto combined = trace("resource_dual.dxil", prefix, both);
    const auto& texture = combined.reads.at(0).handles.at(0);
    check(texture.non_uniform.value() && texture.operations.size() == 2);
    check(!texture.operations[0].lod_query.value().sampler.non_uniform);
    check(texture.operations[1].sample_level.value().lod_query_bit == base + 18663);
    check(texture.operations[1].access_checks.at(0).check_bit == base + 19069);

    const auto mixed = trace("heap_samp_dual.dxil", 0, both);
    const auto& word = mixed.reads.at(0);
    check(!word.handles.at(0).non_uniform.value());
    check(word.handles.at(0).operations.at(0).lod_query.value().sampler.non_uniform);
    check(!word.bound_arrays.at(0).handle.non_uniform.has_value());
}
} // namespace

int main()
{
    const auto mixed = trace("cmp_zero_pair.dxil");
    const auto& ops = mixed.reads.at(0).bound_arrays.at(0).handle.operations;
    check(ops.size() == 5);
    check(level_zero(ops[0]).compare_value_bits == 0u);
    const auto& cmp = ops[1].sample.value();
    check(ops[1].kind == Kind::SampleCmp && cmp.compare_value_bits == 0u);
    check(cmp.clamp_present && cmp.clamp_bits == 0u);
    check(ops[2].kind == Kind::Sample && !ops[2].sample.value().compare_value_bits);
    check(ops[3].kind == Kind::SampleLevel && ops[3].sample_level.value().lod_bits == 0u);
    check(level_zero(ops[4]).compare_value_bits == std::bit_cast<std::uint32_t>(32.0f));

    const auto dynamic = trace("cmp_zero_dynamic.dxil");
    const auto& calls = dynamic.reads.at(1).bound_arrays.at(0).handle.operations;
    check(calls.size() == 2);
    for (const auto& call : calls)
    {
        const auto& sample = level_zero(call);
        check(!sample.compare_value_bits && sample.material_inputs.size() == 2);
        const auto& ref = sample.material_inputs.back();
        check(ref.operand == reclone::render::Sf6SampleInput::Operand::CompareValue &&
              ref.word_byte_offset == 28 && !ref.coordinate);
    }
    check_gathers();
    check_access_status();
    check_lod_queries();
    check_sampler_heap();
    check_resource_heap();
}
