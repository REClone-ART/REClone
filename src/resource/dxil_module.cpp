#include "dxil_reader.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace reclone::resource::dxil
{
namespace
{
const Block* find_block(const Block& parent, std::uint32_t id)
{
    const Block* found = nullptr;
    for (const auto& block : parent.children)
    {
        if (block.id != id) continue;
        check(!found, "Duplicate DXIL block.");
        found = &block;
    }
    return found;
}

const Block& required_block(const Block& parent, std::uint32_t id)
{
    const auto* block = find_block(parent, id);
    check(block, "Missing DXIL block.");
    return *block;
}

// The function name, function type, opcode constant and all argument types
// must agree. Calls outside this profile cannot silently change value IDs.
struct Intrinsic
{
    std::string_view name;
    std::uint32_t opcode;
    Op op;
    std::vector<Tag> signature; // Result first, then opcode and arguments.
};

const Intrinsic& intrinsic(std::string_view name)
{
    using enum Tag;
    static const Intrinsic table[] = {
        {"dx.op.loadInput.i32", 4, Op::LoadInput, {I32, I32, I32, I32, I8, I32}},
        {"dx.op.loadInput.f32", 4, Op::Other, {F32, I32, I32, I32, I8, I32}},
        {"dx.op.storeOutput.f32", 5, Op::Other, {Void, I32, I32, I32, I8, F32}},
        {"dx.op.storeOutput.i32", 5, Op::Other, {Void, I32, I32, I32, I8, I32}},
        {"dx.op.createHandleFromHeap", 218, Op::Heap, {Handle, I32, I32, I1, I1}},
        {"dx.op.createHandleFromBinding", 217, Op::Binding, {Handle, I32, Bind, I32, I1}},
        {"dx.op.annotateHandle", 216, Op::Annotate, {Handle, I32, Handle, Properties}},
        {"dx.op.rawBufferLoad.i32", 139, Op::RawLoad, {RetI, I32, Handle, I32, I32, I8, I32}},
        {"dx.op.textureLoad.f32", 66, Op::TextureLoadF32, {RetF, I32, Handle, I32, I32, I32, I32, I32, I32, I32}},
        {"dx.op.textureLoad.i32", 66, Op::TextureLoadI32, {RetI, I32, Handle, I32, I32, I32, I32, I32, I32, I32}},
        {"dx.op.checkAccessFullyMapped.i32", 71, Op::CheckAccessFullyMapped, {I1, I32, I32}},
        {"dx.op.getDimensions", 72, Op::Dimensions, {Dimensions, I32, Handle, I32}},
        {"dx.op.calculateLOD.f32", 81, Op::CalculateLOD, {F32, I32, Handle, Handle, F32, F32, F32, I1}},
        {"dx.op.sample.f32", 60, Op::Sample,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32, F32}},
        {"dx.op.sampleBias.f32", 61, Op::SampleBias,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32, F32, F32}},
        {"dx.op.sampleLevel.f32", 62, Op::SampleLevel,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32, F32}},
        {"dx.op.sampleGrad.f32", 63, Op::SampleGrad,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32,
          F32, F32, F32, F32, F32, F32, F32}},
        {"dx.op.sampleCmp.f32", 64, Op::SampleCmp,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32, F32, F32}},
        {"dx.op.sampleCmpLevelZero.f32", 65, Op::SampleCmpLevelZero,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32, F32}},
        {"dx.op.textureGather.f32", 73, Op::GatherF32,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32}},
        {"dx.op.textureGather.i32", 73, Op::GatherI32,
         {RetI, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32}},
        {"dx.op.textureGatherCmp.f32", 74, Op::GatherCmpF32,
         {RetF, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32, F32}},
        {"dx.op.textureGatherCmp.i32", 74, Op::GatherCmpI32,
         {RetI, I32, Handle, Handle, F32, F32, F32, F32, I32, I32, I32, F32}}
    };
    for (const auto& item : table)
        if (item.name == name) return item;
    throw std::runtime_error("Unsupported DXIL intrinsic.");
}

class Reader
{
public:
    Reader(const Block& module, PixelShader& shader)
        : types(read_types(required_block(module, 17))), output(shader), values(shader.values)
    {
        for (const auto& block : module.children)
            check(block.id == 0 || block.id == 9 || block.id == 10 || block.id == 11 ||
                  block.id == 12 || block.id == 14 || block.id == 15 || block.id == 17,
                  "Unsupported DXIL module block.");
        functions(module);
        const auto& function = required_block(module, 12);
        if (const auto* constants = find_block(module, 11))
        {
            // Blocks are stored separately from records. Do not assign IDs
            // to constants that appeared on disk after their uses.
            check(!constants->records.empty() && !function.records.empty() &&
                  module.records.back().bit_offset < constants->records.front().bit_offset &&
                  constants->records.back().bit_offset < function.records.front().bit_offset,
                  "Misplaced DXIL module constants.");
            read_constants(*constants, types, output);
        }
        read_metadata(module, types, entry, entry_name, output);
        body(function);
    }

private:
    std::vector<Type> types;
    PixelShader& output;
    std::vector<Value>& values;
    std::vector<const Intrinsic*> functions_by_id;
    std::size_t entry{};
    std::string entry_name;

    void functions(const Block& module)
    {
        const auto& records = module.records;
        check(records.size() >= 4 && records.size() <= 64 &&
              records[0].code == 1 && records[0].operands == std::vector<std::uint64_t>{1} &&
              records[1].code == 2 && ascii(records[1].operands) == "dxil-ms-dx" &&
              records[2].code == 3, "Unsupported DXIL module header.");
        const auto count = records.size() - 3;
        const auto& symbols = required_block(module, 14);
        check(symbols.records.size() == count && symbols.children.empty(), "Invalid DXIL symbol count.");
        std::vector<std::string> names(count);
        std::set<std::string> seen;
        for (const auto& symbol : symbols.records)
        {
            const Words a = symbol.operands;
            check(symbol.code == 1 && a.size() >= 2 && a[0] < count, "Invalid DXIL symbol.");
            auto& name = names[static_cast<std::size_t>(a[0])];
            check(name.empty(), "Duplicate DXIL symbol index.");
            name = ascii(a.subspan(1));
            check(seen.insert(name).second, "Duplicate DXIL symbol name.");
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& record = records[i + 3];
            const Words a = record.operands;
            check(record.code == 8 && a.size() == 15 && a[0] < types.size() && !a[1] && a[2] <= 1 &&
                  !a[3] && std::all_of(a.begin() + 5, a.end(), [](auto n) { return !n; }),
                  "Unsupported DXIL function record.");
            const auto id = static_cast<std::size_t>(a[0]);
            const auto& signature = types[id];
            check(signature.tag == Tag::Function, "Expected a DXIL function type.");
            const auto& parts = signature.parts;
            if (a[2])
            {
                const auto& callee = intrinsic(names[i]);
                check(std::equal(parts.begin(), parts.end(), callee.signature.begin(), callee.signature.end(),
                                 [&](std::size_t t, Tag tag) { return types[t].tag == tag; }),
                      "DXIL intrinsic signature mismatch.");
                functions_by_id.push_back(&callee);
            }
            else
            {
                check(entry_name.empty() && parts.size() == 1 && types[parts[0]].tag == Tag::Void &&
                      !names[i].starts_with("dx.op."), "Expected one DXIL void entry point.");
                entry = i;
                entry_name = names[i];
                functions_by_id.push_back(nullptr);
            }
            values.push_back({Op::Function, id, record.bit_offset});
        }
        check(!entry_name.empty(), "Missing DXIL function body.");
    }

    // Module version 1 encodes instruction operands as distances from the
    // next value. Constants and metadata instead refer to absolute IDs.
    std::size_t relative(std::uint64_t distance) const
    {
        check(distance && distance <= values.size(), "Invalid or forward DXIL instruction operand.");
        return values.size() - static_cast<std::size_t>(distance);
    }

    void call(const Record& record)
    {
        const Words a = record.operands;
        check(a.size() >= 5 && !a[0] && a[1] == (1u << 15), "Unsupported DXIL call convention.");
        const auto callee = relative(a[3]);
        check(callee < functions_by_id.size() && functions_by_id[callee] &&
              values[callee].type == a[2], "Invalid DXIL call target.");
        const auto& spec = *functions_by_id[callee];
        const auto& signature = types[values[callee].type].parts;
        check(a.size() == 3 + signature.size(), "Invalid DXIL call arity.");
        Value result{spec.op, signature.front(), record.bit_offset};
        for (std::size_t i = 1; i < signature.size(); ++i)
        {
            const auto arg = relative(a[3 + i]);
            check(values[arg].type == signature[i], "Invalid DXIL argument type.");
            if (i == 1)
                check(output.integer(arg) == spec.opcode, "DXIL opcode mismatch.");
            else
                result.args.push_back(arg);
        }
        if (spec.op == Op::CheckAccessFullyMapped)
        {
            // Only scalar ResRet has lane 4 in this profile. Require a direct
            // extraction from a call, even if its binding cannot be traced.
            const auto& status = values[result.args[0]];
            check(status.op == Op::Extract && status.number == 4, "Invalid DXIL access status.");
            const auto source = values[status.args[0]].op;
            check(source != Op::Zero && source != Op::Undefined, "Invalid DXIL access status.");
        }
        if (types[result.type].tag != Tag::Void) values.push_back(std::move(result));
    }

    void binary(const Record& record)
    {
        const Words a = record.operands;
        check(a.size() == 3 || a.size() == 4, "Invalid DXIL binary operation.");
        const auto left = relative(a[0]), right = relative(a[1]);
        const auto type = values[left].type;
        const auto tag = types[type].tag;
        check(type == values[right].type && (tag == Tag::I32 || tag == Tag::F32),
              "Unsupported DXIL binary type.");
        const auto flags = a.size() == 4 ? a[3] : 0;
        const auto code = a[2];
        if (tag == Tag::I32)
            check(code <= 12 && flags <= (code <= 2 || code == 7 ? 3u : code <= 4 || code == 8 || code == 9 ? 1u : 0u),
                  "Unsupported DXIL integer operation.");
        else
            check((code <= 2 || code == 4 || code == 6) && flags <= 31, "Unsupported DXIL float operation.");
        const auto op = tag == Tag::I32 && code == 0 ? Op::Add :
                        tag == Tag::I32 && code == 8 ? Op::LogicalShiftRight : Op::Other;
        values.push_back({op, type, record.bit_offset, 0, {left, right}});
    }

    void body(const Block& block)
    {
        const auto& records = block.records;
        check(records.size() >= 2 && records.front().code == 1 &&
              records.front().operands == std::vector<std::uint64_t>{1} &&
              records.back().code == 10 && records.back().operands.empty(),
              "Expected a single DXIL block ending in ret void.");
        check(block.children.size() <= 1, "Unsupported DXIL function subblocks.");
        if (!block.children.empty())
        {
            const auto& constants = block.children.front();
            check(constants.id == 11 && !constants.records.empty() &&
                  records.front().bit_offset < constants.records.front().bit_offset &&
                  constants.records.back().bit_offset < records[1].bit_offset,
                  "Unexpected or misplaced DXIL function constants.");
            read_constants(constants, types, output);
        }
        for (std::size_t i = 1; i + 1 < records.size(); ++i)
        {
            const auto& r = records[i];
            const Words a = r.operands;
            switch (r.code)
            {
            case 34: call(r); break;
            case 2: binary(r); break;
            case 29: // VSELECT encodes true value, false value, then condition.
            {
                check(a.size() == 3, "Invalid DXIL select.");
                const auto type = values[relative(a[0])].type;
                check(type == values[relative(a[1])].type &&
                      (types[type].tag == Tag::F32 || types[type].tag == Tag::I32) &&
                      values[relative(a[2])].op == Op::CheckAccessFullyMapped,
                      "Unsupported DXIL select.");
                // Preserve the result ID without choosing a branch or inferring residency.
                values.push_back({Op::Other, type, r.bit_offset});
                break;
            }
            case 26:
            {
                check(a.size() == 2, "Unsupported DXIL extraction.");
                const auto id = relative(a[0]);
                const auto& type = types[values[id].type];
                check((type.tag == Tag::RetI || type.tag == Tag::RetF || type.tag == Tag::Dimensions) &&
                      a[1] < type.parts.size(), "Invalid DXIL extraction.");
                values.push_back({Op::Extract, type.parts[static_cast<std::size_t>(a[1])], r.bit_offset, a[1], {id}});
                break;
            }
            case 3:
            {
                check(a.size() == 3 && a[1] < types.size(), "Unsupported DXIL cast.");
                const auto id = relative(a[0]);
                const auto src = types[values[id].type].tag;
                const auto dest = static_cast<std::size_t>(a[1]);
                const auto dst = types[dest].tag;
                // DXC can widen the i1 access check for integer (ZExt) or
                // floating-point (UIToFP) output. Its value remains unknown.
                if (a[2] == 1 || a[2] == 5)
                {
                    check(values[id].op == Op::CheckAccessFullyMapped &&
                          dst == (a[2] == 1 ? Tag::I32 : Tag::F32), "Unsupported DXIL status conversion.");
                    values.push_back({Op::Other, dest, r.bit_offset});
                    break;
                }
                // FPToUI and FPToSI can compute gather offsets. Numeric
                // conversions do not retain the input word's bit pattern.
                if (a[2] == 3 || a[2] == 4)
                {
                    check(src == Tag::F32 && dst == Tag::I32, "Unsupported DXIL float conversion.");
                    values.push_back({Op::Other, dest, r.bit_offset});
                    break;
                }
                check(a[2] == 11, "Unsupported DXIL cast.");
                check((src == Tag::I32 && dst == Tag::F32) || (src == Tag::F32 && dst == Tag::I32),
                      "Unsupported DXIL bitcast types.");
                values.push_back({Op::Bitcast, dest, r.bit_offset, 0, {id}});
                break;
            }
            default: throw std::runtime_error("Unsupported DXIL instruction.");
            }
        }
    }
};
} // namespace

// SFI0 uses bits 25/26, whereas dx.entryPoints uses bits 30/31.
bool PixelShader::declares_sampler_heap() const
{
    return (feature_info & (1ull << 26)) && (entry_flags & (1ull << 31));
}

bool PixelShader::declares_resource_heap() const
{
    return (feature_info & (1ull << 25)) && (entry_flags & (1ull << 30));
}

PixelShader read_pixel_shader(std::span<const std::byte> payload)
{
    const auto bitcode = read_bitcode(payload);
    PixelShader shader;
    shader.bitcode_offset = bitcode.bitcode_offset;
    shader.feature_info = bitcode.feature_info;
    Reader{bitcode.module, shader};
    return shader;
}
} // namespace reclone::resource::dxil
