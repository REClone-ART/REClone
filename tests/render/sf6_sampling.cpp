#include "reclone/render/sf6_dxil.hpp"

#include <bit>
#include <filesystem>
#include <fstream>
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
    check(op.kind == Kind::SampleCmpLevelZero && !op.sample_level && op.sample.has_value());
    const auto& sample = *op.sample;
    check(!sample.clamp_present && !sample.clamp_bits && !sample.bias_bits);
    return sample;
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
}
