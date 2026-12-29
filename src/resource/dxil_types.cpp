#include "dxil_reader.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace reclone::resource::dxil
{
std::string ascii(Words words)
{
    check(words.size() <= 1024, "DXIL identifier too long.");
    std::string text;
    for (auto c : words)
    {
        check(c >= 32 && c <= 126, "Invalid DXIL identifier.");
        text.push_back(static_cast<char>(c));
    }
    return text;
}

namespace
{
Tag structure(std::string_view name, const std::vector<Type>& types, const Type& type)
{
    // Do not classify a renamed, differently shaped aggregate as a DXIL type.
    using enum Tag;
    auto match = [&](Tag tag, std::initializer_list<Tag> fields)
    {
        check(std::equal(type.parts.begin(), type.parts.end(), fields.begin(), fields.end(),
                         [&](std::size_t id, Tag field) { return types[id].tag == field; }),
              "Invalid DXIL structure layout.");
        return tag;
    };
    if (name == "dx.types.Handle")
    {
        match(Handle, {Pointer});
        check(types[types[type.parts[0]].parts[0]].tag == I8, "Invalid DXIL handle pointer.");
        return Handle;
    }
    if (name == "dx.types.ResBind") return match(Bind, {I32, I32, I32, I8});
    if (name == "dx.types.ResourceProperties") return match(Properties, {I32, I32});
    if (name == "dx.types.ResRet.i32") return match(RetI, {I32, I32, I32, I32, I32});
    if (name == "dx.types.ResRet.f32") return match(RetF, {F32, F32, F32, F32, I32});
    if (name == "dx.types.Dimensions") return match(Dimensions, {I32, I32, I32, I32});
    if (name == "struct.SamplerState") return match(SamplerState, {I32});
    if (name == "struct.SamplerComparisonState") return match(SamplerComparisonState, {I32});
    return Struct;
}

Tag scalar(std::uint64_t width)
{
    switch (width)
    {
    case 1: return Tag::I1;
    case 8: return Tag::I8;
    case 16: return Tag::I16;
    case 32: return Tag::I32;
    case 64: return Tag::I64;
    default: throw std::runtime_error("Unsupported DXIL integer width.");
    }
}
} // namespace

std::vector<Type> read_types(const Block& block)
{
    check(block.children.empty() && !block.records.empty(), "Invalid DXIL types block.");
    const auto& count = block.records.front();
    check(count.code == 1 && count.operands.size() == 1 && count.operands[0] <= 4096,
          "Invalid DXIL type count.");
    std::vector<Type> types;
    std::set<std::string> names;
    std::string name;
    for (std::size_t i = 1; i < block.records.size(); ++i)
    {
        const auto& r = block.records[i];
        const Words a = r.operands;
        check(name.empty() || r.code == 20, "Expected a named DXIL structure.");
        if (r.code == 19)
        {
            name = ascii(a);
            check(!name.empty() && names.insert(name).second, "Invalid DXIL structure name.");
            continue;
        }
        check(types.size() < count.operands[0], "Too many DXIL types.");
        auto ids = [&](Tag tag, Words fields)
        {
            Type result{tag};
            for (auto id : fields)
            {
                check(id < types.size(), "Invalid or forward DXIL type reference.");
                result.parts.push_back(static_cast<std::size_t>(id));
            }
            return result;
        };
        switch (r.code)
        {
        case 2: case 3: case 16:
            check(a.empty(), "Invalid DXIL scalar type.");
            types.push_back({r.code == 2 ? Tag::Void : r.code == 3 ? Tag::F32 : Tag::Metadata});
            break;
        case 7:
            check(a.size() == 1, "Invalid DXIL integer type.");
            types.push_back({scalar(a[0]), {}, a[0]});
            break;
        case 8:
            check(a.size() == 2 && !a[1], "Unsupported DXIL pointer address space.");
            types.push_back(ids(Tag::Pointer, a.first(1)));
            break;
        case 11: case 12:
            check(a.size() == 2 && a[0] <= UINT32_MAX && (r.code == 11 || a[0]), "Invalid DXIL sequence.");
            types.push_back(ids(r.code == 11 ? Tag::Array : Tag::Vector, a.last(1)));
            types.back().count = a[0];
            break;
        case 20:
        {
            check(!name.empty() && !a.empty() && !a[0], "Unsupported DXIL structure.");
            auto type = ids(Tag::Struct, a.subspan(1));
            type.tag = structure(name, types, type);
            types.push_back(std::move(type));
            name.clear();
            break;
        }
        case 21:
            check(a.size() >= 2 && a.size() <= 32 && !a[0], "Invalid DXIL function type.");
            types.push_back(ids(Tag::Function, a.subspan(1)));
            break;
        default: throw std::runtime_error("Unsupported DXIL type record.");
        }
    }
    check(name.empty() && types.size() == count.operands[0], "Incomplete DXIL type table.");
    return types;
}

std::optional<std::uint32_t> PixelShader::integer(std::size_t id) const
{
    const auto& v = values.at(id);
    if (v.op == Op::Zero) return 0;
    if (v.op != Op::Integer || v.number > UINT32_MAX) return {};
    return static_cast<std::uint32_t>(v.number);
}

std::uint32_t PixelShader::field(std::size_t id, std::size_t index) const
{
    const auto& v = values.at(id);
    if (v.op == Op::Zero) return 0;
    check(v.op == Op::Aggregate && index < v.args.size(), "Expected a constant DXIL aggregate.");
    const auto result = integer(v.args[index]);
    check(result.has_value(), "Expected a constant DXIL field.");
    return *result;
}

void read_constants(const Block& block, std::span<const Type> types, PixelShader& shader)
{
    check(block.children.empty(), "Unexpected nested DXIL constants.");
    std::size_t current = types.size();
    for (const auto& r : block.records)
    {
        const Words a = r.operands;
        if (r.code == 1)
        {
            check(a.size() == 1 && a[0] < types.size(), "Invalid DXIL constant type.");
            current = static_cast<std::size_t>(a[0]);
            continue;
        }
        check(current < types.size(), "Missing DXIL constant type.");
        const auto& type = types[current];
        Value v{Op::Other, current, r.bit_offset};
        switch (r.code)
        {
        case 2: case 3:
            check(a.empty() && type.tag != Tag::Function && type.tag != Tag::Void && type.tag != Tag::Metadata,
                  "Invalid DXIL zero or undefined constant.");
            v.op = r.code == 2 ? Op::Zero : Op::Undefined;
            break;
        case 4:
        {
            check(a.size() == 1 && type.tag >= Tag::I1 && type.tag <= Tag::I64,
                  "Invalid DXIL integer constant.");
            // LLVM rotates the sign into bit zero, using 1 for INT64_MIN.
            const auto magnitude = a[0] >> 1;
            const auto limit = std::uint64_t{1} << (type.count - 1);
            const bool negative = (a[0] & 1) != 0;
            check(a[0] == 1 ? type.count == 64 : negative ? magnitude <= limit : magnitude < limit,
                  "Out of range DXIL integer constant.");
            v.op = Op::Integer;
            v.number = a[0] == 1 ? limit : negative ? (0 - magnitude) & (limit + (limit - 1)) : magnitude;
            break;
        }
        case 6:
            check(a.size() == 1 && a[0] <= UINT32_MAX && type.tag == Tag::F32, "Invalid DXIL float.");
            v.op = Op::Float;
            v.number = a[0]; // Preserve the binary32 encoding, including signed zero.
            break;
        case 7:
            check((type.tag == Tag::Bind || type.tag == Tag::Properties) && a.size() == type.parts.size(),
                  "Unsupported DXIL constant structure.");
            v.op = Op::Aggregate;
            for (std::size_t i = 0; i < a.size(); ++i)
            {
                check(a[i] < shader.values.size(), "Invalid DXIL field reference.");
                const auto id = static_cast<std::size_t>(a[i]);
                check(shader.values[id].type == type.parts[i] && shader.integer(id).has_value(),
                      "Invalid DXIL field value.");
                v.args.push_back(id);
            }
            break;
        case 22:
            check(type.tag == Tag::Array && a.size() == type.count && types[type.parts[0]].tag == Tag::I32 &&
                  std::all_of(a.begin(), a.end(), [](auto n) { return n <= UINT32_MAX; }),
                  "Unsupported DXIL constant data.");
            break;
        default: throw std::runtime_error("Unsupported DXIL constant record.");
        }
        shader.values.push_back(std::move(v));
    }
}
} // namespace reclone::resource::dxil
