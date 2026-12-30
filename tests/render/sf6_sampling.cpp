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
render::Sf6DxilTrace trace(const std::filesystem::path& path)
{
    const auto size = std::filesystem::file_size(path);
    check(size > 0 && size <= resource::sf6_mmtr_limit);
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    std::ifstream input(path, std::ios::binary);
    check(input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size)).good());

    resource::Sf6Program program{};
    program.payloads[5].size = bytes.size();
    auto& srv = program.declarations.emplace_back();
    srv.kind = resource::Sf6ResourceKind::ShaderResource;
    srv.name = "BindlessBuffer";
    srv.type = 0x80;
    srv.stage_mask = 0x10;
    srv.slots[4] = 0;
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
}
