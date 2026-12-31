#include "dxil_reader.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <utility>

namespace reclone::resource::dxil
{
namespace
{
// Metadata node operands are nullable, one-based references. The named
// directory instead contains zero-based IDs. Neither uses SSA distances.
class Metadata
{
public:
    Metadata(const Block& module, std::span<const Type> types, const PixelShader& shader)
        : type_table(types), values(shader.values)
    {
        for (const auto& block : module.children)
        {
            if (block.id != 15) continue;
            check(block.children.empty(), "Unexpected nested DXIL metadata.");
            const auto& records = block.records;
            for (std::size_t i = 0; i < records.size(); ++i)
            {
                const auto& r = records[i];
                const Words a = r.operands;
                switch (r.code)
                {
                case 1: // String
                    check(a.size() <= 1024, "DXIL metadata string too long.");
                    break;
                case 2: // Typed module value
                    check(a.size() == 2 && a[0] < types.size() && a[1] < values.size(),
                          "Invalid DXIL metadata value.");
                    check_value(static_cast<std::size_t>(a[0]), static_cast<std::size_t>(a[1]));
                    break;
                case 3: // Tuple. Accept acyclic references to earlier nodes only.
                    for (auto ref : a) check(ref <= nodes.size(), "Invalid DXIL metadata reference.");
                    break;
                case 4:
                {
                    check(!a.empty() && ++i < records.size(), "Missing DXIL named metadata.");
                    const auto& directory = records[i];
                    check(directory.code == 10 && directory.operands.size() == 1 &&
                          directory.operands[0] < nodes.size(), "Invalid DXIL named node.");
                    const auto id = directory.operands[0] + 1;
                    check(named.emplace(ascii(a), id).second, "Duplicate DXIL named node.");
                    (void)tuple(id);
                    continue;
                }
                case 6: // Metadata kind registry. These records consume no IDs.
                    check(a.size() >= 2, "Empty DXIL metadata kind.");
                    continue;
                default: throw std::runtime_error("Unsupported DXIL metadata record.");
                }
                nodes.push_back(&r);
            }
        }
    }

    void extract(std::size_t entry, std::string_view name, PixelShader& shader) const
    {
        const auto version = tuple(lookup("dx.version"), 2);
        const auto model = tuple(lookup("dx.shaderModel"), 3);
        check(number(version[0]) == 1 && number(version[1]) == 6 &&
              text(model[0]) == "ps" && number(model[1]) == 6 && number(model[2]) == 6,
              "Expected a DXIL 1.6 pixel shader for shader model 6.6.");
        const auto point = tuple(lookup("dx.entryPoints"), 5);
        check(value_id(point[0]) == entry && text(point[1]) == name, "Mismatched DXIL entry point.");
        check(point[3] == lookup("dx.resources"), "Inconsistent DXIL resource tables.");
        shader.entry_flags = entry_flags(point[4]);
        if (point[2]) inputs(tuple(point[2], 3)[0], shader);
        if (point[3])
        {
            const auto resources = tuple(point[3], 4);
            srvs(resources[0], shader);
            samplers(resources[3], shader);
        }
    }

private:
    std::span<const Type> type_table;
    std::span<const Value> values;
    std::vector<const Record*> nodes;
    std::map<std::string, std::uint64_t, std::less<>> named;

    void check_value(std::size_t type, std::size_t id) const
    {
        const auto& v = values[id];
        const auto& t = type_table[type];
        if (v.op == Op::Function)
            check(t.tag == Tag::Pointer && t.parts[0] == v.type, "Invalid DXIL function pointer.");
        else
            check(v.type == type, "DXIL metadata type mismatch.");
    }

    std::uint64_t lookup(std::string_view name) const
    {
        const auto it = named.find(name);
        return it == named.end() ? 0 : it->second;
    }

    Words node(std::uint64_t ref, std::uint32_t code) const
    {
        check(ref && ref <= nodes.size(), "Invalid DXIL metadata ID.");
        const auto& r = *nodes[static_cast<std::size_t>(ref - 1)];
        check(r.code == code, "Wrong DXIL metadata node kind.");
        return r.operands;
    }

    Words tuple(std::uint64_t ref) const { return node(ref, 3); }
    Words tuple(std::uint64_t ref, std::size_t size) const
    {
        const auto t = tuple(ref);
        check(t.size() == size, "Wrong DXIL metadata field count.");
        return t;
    }

    std::string text(std::uint64_t ref) const { return ascii(node(ref, 1)); }
    std::size_t value_id(std::uint64_t ref) const { return static_cast<std::size_t>(node(ref, 2)[1]); }

    bool is_integer(const Value& value, Tag tag) const
    {
        return type_table[value.type].tag == tag && (value.op == Op::Zero || value.op == Op::Integer);
    }

    std::uint32_t number(std::uint64_t ref, Tag tag = Tag::I32) const
    {
        const auto& v = values[value_id(ref)];
        check(is_integer(v, tag), "Expected a typed DXIL metadata integer.");
        return static_cast<std::uint32_t>(v.number);
    }

    // Optional entry properties are tag/value pairs. Do not treat a flag
    // constant elsewhere in the module as evidence for this entry point.
    std::uint64_t entry_flags(std::uint64_t ref) const
    {
        if (!ref || nodes.at(ref - 1)->code != 3) return 0;
        const auto fields = tuple(ref);
        if (fields.size() % 2) return 0;
        std::optional<std::uint64_t> flags;
        for (std::size_t i = 0; i < fields.size(); i += 2)
        {
            const auto key = fields[i], data = fields[i + 1];
            if (!key || !data || nodes.at(key - 1)->code != 2) return 0;
            const auto& tag = values[value_id(key)];
            if (!is_integer(tag, Tag::I32)) return 0;
            if (tag.number != 0) continue;
            if (flags || nodes.at(data - 1)->code != 2) return 0;
            const auto& value = values[value_id(data)];
            if (!is_integer(value, Tag::I64)) return 0;
            flags = value.number;
        }
        return flags.value_or(0);
    }

    void inputs(std::uint64_t ref, PixelShader& shader) const
    {
        if (!ref) return;
        const auto elements = tuple(ref);
        check(elements.size() <= 128, "Too many DXIL pixel inputs.");
        std::set<std::pair<std::string, std::uint32_t>> seen;
        std::array<unsigned, 32> occupied{};
        for (std::size_t i = 0; i < elements.size(); ++i)
        {
            const auto f = tuple(elements[i], 11);
            const auto id = number(f[0]);
            const auto name = text(f[1]);
            auto folded = name;
            for (char& c : folded)
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            const auto rows = number(f[6]), cols = number(f[7], Tag::I8);
            const auto first_row = number(f[8]), first_col = number(f[9], Tag::I8);
            check(id == i && !name.empty() && rows && rows <= occupied.size() &&
                  first_row <= occupied.size() - rows && cols && cols <= 4 && first_col <= 4 - cols,
                  "Invalid DXIL input signature element.");
            const auto lanes = ((1u << cols) - 1) << first_col;
            const auto component = number(f[2], Tag::I8), semantic = number(f[3], Tag::I8);
            const auto interpolation = number(f[5], Tag::I8);
            const auto indices = tuple(f[4], rows);
            // loadInput selects a logical element, relative row and column.
            // Two different elements can occupy the same hardware register.
            for (std::uint32_t row = 0; row < rows; ++row)
            {
                auto& used = occupied[first_row + row];
                check(!(used & lanes), "Overlapping DXIL pixel inputs.");
                used |= lanes;
                const auto index = number(indices[row]);
                check(seen.emplace(folded, index).second, "Duplicate DXIL semantic index.");
                if (index == 0 && component == 5 && semantic == 0 && interpolation == 1)
                    shader.inputs.push_back({id, row, name});
            }
        }
    }

    // Only track layouts that fit a four-word material row. Zero means
    // unknown. Type references point backwards, so even nested records
    // with shared field types need just one pass and no recursive expansion.
    std::vector<std::uint8_t> material_widths() const
    {
        std::vector<std::uint8_t> widths;
        widths.reserve(type_table.size());
        for (const auto& type : type_table)
        {
            std::uint64_t words = 0;
            if (type.tag == Tag::I32 || type.tag == Tag::F32) words = 1;
            else if (type.tag == Tag::Array || type.tag == Tag::Vector)
            {
                const auto element = type.parts.front();
                const auto scalar = type_table[element].tag;
                if (type.tag == Tag::Array || scalar == Tag::I32 || scalar == Tag::F32)
                    words = type.count * widths[element];
            }
            else if (type.tag == Tag::Struct && type.parts.size() <= 4)
            {
                for (auto id : type.parts)
                {
                    if (!widths[id]) { words = 0; break; }
                    words += widths[id];
                }
            }
            widths.push_back(words <= 4 ? static_cast<std::uint8_t>(words) : 0);
        }
        return widths;
    }

    // Recover component width from the resource's LLVM element type. The
    // metadata tag supplies signedness, which LLVM's i32 alone cannot encode.
    std::optional<std::uint32_t> array_details(const Binding& srv, const Type& array,
                                                std::uint32_t samples, Words properties) const
    {
        if (samples || srv.count < 2 || srv.count == UINT32_MAX ||
            array.tag != Tag::Array || array.count != srv.count) return {};
        const auto& resource = type_table[array.parts.front()];
        if (resource.tag != Tag::Struct || resource.parts.empty()) return {};
        const auto& field = type_table[resource.parts.front()];
        if (srv.kind == 11)
        {
            if (!properties.empty() || resource.parts.size() != 1 || field.tag != Tag::I32) return {};
            return 0;
        }
        // DXC's TextureCube wrapper contains only the return type. Other
        // supported textures also carry a one-word mips wrapper.
        if (srv.kind == 5)
        {
            if (resource.parts.size() != 1) return {};
        }
        else
        {
            if (resource.parts.size() != 2) return {};
            const auto& mips = type_table[resource.parts[1]];
            if (mips.tag != Tag::Struct || mips.parts.size() != 1 ||
                type_table[mips.parts.front()].tag != Tag::I32) return {};
        }
        if (properties.size() != 2 || number(properties[0]) != 0) return {};
        const auto component = number(properties[1]);
        if (component != 4 && component != 5 && component != 9) return {};
        const bool vector = field.tag == Tag::Vector;
        const auto count = vector ? field.count : 1;
        const auto scalar = vector ? type_table[field.parts.front()].tag : field.tag;
        if (count > 4 || scalar != (component == 9 ? Tag::F32 : Tag::I32)) return {};
        return component | (static_cast<std::uint32_t>(count) << 8);
    }

    // SRV and sampler metadata share the six leading fields. Check each
    // class in its own register space before matching a binding constant.
    BindingRange binding_range(Words f, const Type& pointee) const
    {
        const BindingRange range{number(f[3]), number(f[4]), number(f[5])};
        if (range.count == UINT32_MAX)
            check(pointee.tag == Tag::Array && !pointee.count, "Invalid unbounded DXIL resource.");
        else
            check(range.count && range.count - 1 <= UINT32_MAX - range.lower, "Invalid DXIL binding range.");
        return range;
    }

    static void sort_ranges(auto& ranges, const char* message)
    {
        std::sort(ranges.begin(), ranges.end(), [](const auto& a, const auto& b) { return a.key() < b.key(); });
        for (std::size_t i = 1; i < ranges.size(); ++i)
            check(ranges[i - 1].space != ranges[i].space || ranges[i - 1].upper() < ranges[i].lower, message);
    }

    void samplers(std::uint64_t ref, PixelShader& shader) const
    {
        if (!ref) return;
        const auto entries = tuple(ref);
        check(entries.size() <= 1024, "Too many DXIL pixel samplers.");
        for (const auto item : entries)
        {
            const auto f = tuple(item, 8);
            const auto& variable = values[value_id(f[1])];
            check(number(f[0]) == shader.samplers.size() && type_table[variable.type].tag == Tag::Pointer &&
                  variable.op == Op::Undefined, "Invalid DXIL sampler identity.");
            (void)text(f[2]); // The compiler can strip the name.
            const auto& type = type_table[type_table[variable.type].parts.front()];
            const auto range = binding_range(f, type);
            const bool array = type.tag == Tag::Array;
            const auto element = array ? type_table[type.parts.front()].tag : type.tag;
            const auto kind = number(f[6]);
            if (f[7]) (void)tuple(f[7]);
            auto mode = SamplerMode::Unsupported;
            if (!f[7] && (array ? type.count == range.count : range.count == 1))
            {
                if (kind == 0 && element == Tag::SamplerState) mode = SamplerMode::Ordinary;
                if (kind == 1 && element == Tag::SamplerComparisonState) mode = SamplerMode::Comparison;
            }
            shader.samplers.push_back({range, mode});
        }
        sort_ranges(shader.samplers, "Overlapping DXIL pixel sampler ranges.");
    }

    void srvs(std::uint64_t ref, PixelShader& shader) const
    {
        if (!ref) return;
        const auto entries = tuple(ref);
        check(entries.size() <= 1024, "Too many DXIL pixel SRVs.");
        const auto widths = material_widths();
        for (const auto item : entries)
        {
            const auto f = tuple(item, 9);
            const auto& variable = values[value_id(f[1])];
            check(number(f[0]) == shader.srvs.size() && type_table[variable.type].tag == Tag::Pointer &&
                  variable.op == Op::Undefined, "Invalid DXIL SRV identity.");
            const auto& pointee = type_table[type_table[variable.type].parts.front()];
            Binding srv{binding_range(f, pointee), number(f[6]), 0, text(f[2])};
            const auto samples = number(f[7]);
            check(srv.kind != 12 || !samples, "Invalid DXIL structured SRV sample count.");
            const auto properties = f[8] ? tuple(f[8]) : Words{};
            if (!properties.empty())
            {
                check(properties.size() <= 32 && properties.size() % 2 == 0, "Invalid DXIL SRV properties.");
                std::set<std::uint32_t> tags;
                for (std::size_t i = 0; i < properties.size(); i += 2)
                {
                    const auto tag = number(properties[i]);
                    check(tags.insert(tag).second, "Duplicate DXIL SRV property.");
                    // A stride alongside a typed or unknown property does
                    // not establish the structured material arena.
                    if (tag == 1 && properties.size() == 2)
                    {
                        srv.stride = number(properties[i + 1]);
                        srv.four_word_element = pointee.tag == Tag::Struct && pointee.parts.size() == 1 &&
                                                widths[pointee.parts.front()] == 4;
                    }
                }
            }
            srv.array_details = array_details(srv, pointee, samples, properties);
            shader.srvs.push_back(std::move(srv));
        }
        sort_ranges(shader.srvs, "Overlapping DXIL pixel SRV ranges.");
    }
};
} // namespace

void read_metadata(const Block& module, std::span<const Type> types, std::size_t entry,
                   std::string_view name, PixelShader& shader)
{
    Metadata(module, types, shader).extract(entry, name, shader);
}
} // namespace reclone::resource::dxil
