#include "dxil_bitstream.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/resource/sf6_mmtr.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace reclone::resource::dxil
{
namespace
{
using Bytes = std::span<const std::byte>;
constexpr std::uint32_t dxil = 0x4c495844;
constexpr std::uint32_t sfi0 = 0x30494653;

void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

// Account for every part in directory order. STAT may itself contain a
// bitcode header, so searching the payload for a magic byte pattern is unsafe.
Bytes program(Bytes payload, std::uint64_t& feature_info)
{
    require(payload.size() >= 32 && payload.size() <= sf6_mmtr_limit, "Invalid DXBC size.");
    core::BinaryReader header(payload);
    require(header.read_u32() == 0x43425844, "Expected DXBC.");
    header.skip(16); // Opaque digest
    require(header.read_u32() == 1 && header.read_u32() == payload.size(), "Invalid DXBC header.");
    const auto count = header.read_u32();
    require(count <= 64 && count <= header.remaining() / 4, "Invalid DXBC part count.");
    std::size_t next = 32 + 4 * count;
    Bytes code;
    bool saw_features = false;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        require(header.read_u32() == next && payload.size() - next >= 8, "Invalid DXBC part offset.");
        core::BinaryReader part(payload.subspan(next));
        const auto kind = part.read_u32();
        const auto size = part.read_u32();
        require(size % 4 == 0 && size <= part.remaining(), "Invalid DXBC part size.");
        next += 8 + size;
        if (kind == sfi0)
        {
            // Ambiguous or unfamiliar feature records cannot affirm a flag.
            // Leave unrelated inspection of the executable part available.
            feature_info = !saw_features && size == 8 ? part.read_u64() : 0;
            saw_features = true;
        }
        if (kind != dxil) continue;

        require(code.empty() && size >= 28, "Duplicate or truncated DXIL part.");
        // PS 6.6, DXIL 1.6. BitcodeOffset is relative to the inner
        // bitcode header, eight bytes after the program header starts.
        require(part.read_u32() == 0x66 && part.read_u32() == size / 4 &&
                part.read_u32() == dxil && part.read_u32() == 0x106 &&
                part.read_u32() == 16 && part.read_u32() == size - 24, "Expected a DXIL 1.6 pixel program.");
        code = part.read_bytes(size - 24);
    }
    require(next == payload.size() && !code.empty(), "Incomplete DXBC program directory.");
    return code;
}

std::uint32_t narrow(std::uint64_t value)
{
    require(value <= UINT32_MAX, "DXIL bitcode value exceeds 32 bits.");
    return static_cast<std::uint32_t>(value);
}

enum class Encoding { Literal = 0, Fixed = 1, Vbr = 2, Array = 3, Char6 = 4 };
struct Field
{
    Encoding encoding;
    std::uint64_t value;
};
using Abbreviation = std::vector<Field>;
using Table = std::vector<Abbreviation>;

class Reader
{
    Bytes data;
    std::size_t origin, pos{}, end;
    std::map<std::uint32_t, Table> inherited;
    bool saw_info{};
    // Limit both encoded objects and expanded records. An abbreviation
    // can produce many literals without consuming any further bits.
    std::size_t blocks{}, definitions{}, records{}, operands_left = 1u << 20;

    std::uint64_t bits(unsigned width)
    {
        require(width <= end - pos, "Truncated DXIL bitcode.");
        std::uint64_t result{};
        for (unsigned shift = 0; shift < width;)
        {
            const auto start = static_cast<unsigned>(pos % 8);
            const auto take = std::min(width - shift, 8 - start);
            const auto byte = std::to_integer<unsigned>(data[pos / 8]);
            result |= std::uint64_t{(byte >> start) & ((1u << take) - 1)} << shift;
            shift += take;
            pos += take;
        }
        return result;
    }

    std::uint64_t vbr(unsigned width)
    {
        const auto flag = std::uint64_t{1} << (width - 1);
        std::uint64_t value{};
        for (unsigned shift = 0; ; shift += width - 1)
        {
            const auto part = bits(width);
            const auto chunk = part & (flag - 1);
            require(shift < 64 && chunk <= (UINT64_MAX >> shift), "DXIL VBR overflow.");
            value |= chunk << shift;
            if (!(part & flag)) return value;
        }
    }

    void align()
    {
        require(!bits(static_cast<unsigned>((32 - pos % 32) % 32)), "Nonzero DXIL bitcode padding.");
    }

    Abbreviation definition()
    {
        const auto count = narrow(vbr(5));
        require(count && count <= 128 && ++definitions <= 1024, "Invalid DXIL abbreviation size or count.");
        Abbreviation fields;
        for (std::uint32_t i = 0; i < count; ++i)
        {
            if (bits(1))
            {
                fields.push_back({Encoding::Literal, vbr(8)});
                continue;
            }
            const auto tag = bits(3);
            require(tag >= 1 && tag <= (i ? 4u : 2u), "Unsupported DXIL abbreviation encoding.");
            auto encoding = static_cast<Encoding>(tag);
            std::uint64_t width{};
            if (encoding == Encoding::Fixed || encoding == Encoding::Vbr)
            {
                width = vbr(5);
                require(width <= 32 && (encoding != Encoding::Vbr || width != 1), "Invalid DXIL field width.");
                if (!width) encoding = Encoding::Literal; // DXC encodes a constant zero this way.
            }
            if (encoding == Encoding::Array)
                require(i > 0 && i + 2 == count, "Misplaced DXIL abbreviation array.");
            fields.push_back({encoding, width});
        }
        if (count >= 2 && fields[count - 2].encoding == Encoding::Array)
            require(fields.back().encoding != Encoding::Literal, "Invalid DXIL array element type.");
        return fields;
    }

    std::uint64_t scalar(Field f)
    {
        constexpr std::string_view chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._";
        switch (f.encoding)
        {
        case Encoding::Literal: return f.value;
        case Encoding::Fixed: return bits(static_cast<unsigned>(f.value));
        case Encoding::Vbr: return vbr(static_cast<unsigned>(f.value));
        case Encoding::Char6: return static_cast<unsigned char>(chars[static_cast<std::size_t>(bits(6))]);
        default: throw std::runtime_error("Invalid DXIL scalar encoding.");
        }
    }

    void append(Record& record, Field field, std::uint64_t count)
    {
        require(count <= 65536 - record.operands.size() && count <= operands_left,
                "DXIL operand budget exceeded.");
        operands_left -= static_cast<std::size_t>(count);
        for (std::uint64_t i = 0; i < count; ++i) record.operands.push_back(scalar(field));
    }

    Record record(std::size_t start, const Abbreviation* abbrev)
    {
        require(++records <= 65536, "Too many DXIL records.");
        Record result{0, origin + start, {}};
        if (!abbrev)
        {
            result.code = narrow(vbr(6));
            append(result, {Encoding::Vbr, 6}, vbr(6));
            return result;
        }
        result.code = narrow(scalar(abbrev->front()));
        for (std::size_t i = 1; i < abbrev->size(); ++i)
        {
            if ((*abbrev)[i].encoding == Encoding::Array)
            {
                append(result, abbrev->back(), vbr(6));
                break;
            }
            append(result, (*abbrev)[i], 1);
        }
        return result;
    }

    Block block(unsigned depth)
    {
        const auto id = narrow(vbr(8));
        const auto width = narrow(vbr(4));
        require(depth <= 8 && ++blocks <= 1024 && width >= 2 && width <= 32,
                "Invalid DXIL bitcode block nesting, count or width.");
        require(depth == 1 ? id == 8 : id > 8 || (!id && depth == 2 && !saw_info),
                "Unsupported DXIL bitcode block.");
        if (!id) saw_info = true;
        align();
        const auto words = bits(32);
        require(words && words <= (end - pos) / 32, "Invalid DXIL block extent.");
        const auto parent_end = end;
        end = pos + static_cast<std::size_t>(words) * 32;

        Block result{id, {}, {}};
        const auto& shared = inherited[id];
        Table local;
        Table* target = id ? &local : nullptr;
        while (true)
        {
            const auto start = pos;
            const auto tag = bits(width);
            if (tag == 0)
            {
                align();
                require(pos == end, "Unclaimed DXIL block words.");
                end = parent_end;
                return result;
            }
            if (tag == 1)
            {
                require(id != 0, "Nested DXIL block in BLOCKINFO.");
                result.children.push_back(block(depth + 1));
                continue;
            }
            if (tag == 2)
            {
                require(target != nullptr, "DXIL abbreviation without a block ID.");
                target->push_back(definition());
                continue;
            }

            const Abbreviation* abbrev = nullptr;
            if (tag >= 4)
            {
                const auto index = static_cast<std::size_t>(tag - 4);
                require(index < shared.size() + local.size(), "Undefined DXIL abbreviation.");
                abbrev = index < shared.size() ? &shared[index] : &local[index - shared.size()];
            }
            auto entry = record(start, abbrev);
            if (!id) // BLOCKINFO assigns definitions to a subsequent block type.
            {
                require(entry.code == 1 && entry.operands.size() == 1 && entry.operands[0] > 8,
                        "Unsupported DXIL BLOCKINFO record.");
                target = &inherited[narrow(entry.operands[0])];
            }
            result.records.push_back(std::move(entry));
        }
    }

public:
    Reader(Bytes code, std::size_t offset) : data(code), origin(offset * 8), end(code.size() * 8) {}

    Block module()
    {
        require(bits(32) == 0xdec04342 && bits(2) == 1, "Missing LLVM bitcode module.");
        auto result = block(1);
        require(pos == end, "Unexpected bytes after DXIL module.");
        return result;
    }
};
} // namespace

Bitcode read_bitcode(Bytes payload)
{
    std::uint64_t feature_info{};
    const auto code = program(payload, feature_info);
    const auto offset = static_cast<std::size_t>(code.data() - payload.data());
    return {offset, Reader(code, offset).module(), feature_info};
}
} // namespace reclone::resource::dxil
