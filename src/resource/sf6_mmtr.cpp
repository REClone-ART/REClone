#include "reclone/resource/sf6_mmtr.hpp"
#include "reclone/core/binary_reader.hpp"
#include "name_hash.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
using core::BinaryReader;
using Bytes = std::span<const std::byte>;
constexpr std::size_t stride = 264;

void require(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

// Identical references are common across targets. A table cannot be reused
// with another kind or length, and no pointer can enter an existing object.
enum class Section { Name, Binding, Metadata, Variables, State, Compact, Payload };

struct Region
{
    std::size_t size, alignment;
    Section role;
    unsigned kind;
};

class Reader
{
    Bytes file;
    std::size_t first{}, boundary{};
    std::map<std::size_t, Region> regions;
    std::size_t names_left = 4u << 20;
    std::size_t records_left = 65536;

    void charge(std::size_t count)
    {
        require(count <= records_left, "SF6 MMTR declaration budget exceeded.");
        records_left -= count;
    }

    std::size_t checked(std::uint64_t address, std::size_t size, bool shader = false) const
    {
        const auto limit = shader ? file.size() : boundary;
        require(address >= (shader ? boundary : first) && address <= limit && size <= limit - address,
                "SF6 MMTR offset or size outside its section.");
        return static_cast<std::size_t>(address);
    }

    BinaryReader section(std::uint64_t address, std::size_t size, Section role,
                         unsigned kind = 0, std::size_t alignment = 8)
    {
        const auto start = checked(address, size, role == Section::Payload);
        require(size && start % alignment == 0, "Invalid SF6 MMTR alignment.");
        const auto [it, fresh] = regions.try_emplace(start, Region{size, alignment, role, kind});
        const auto& prior = it->second;
        require(fresh || (prior.size == size && prior.role == role && prior.kind == kind),
                "Conflicting SF6 MMTR section alias.");
        return BinaryReader(file.subspan(start, size));
    }

    void check_coverage() const
    {
        std::size_t end = first;
        for (const auto& [start, region] : regions)
        {
            const auto padding = (region.alignment - end % region.alignment) % region.alignment;
            require(start == end + padding, "Overlap or unclaimed SF6 MMTR bytes.");
            for (std::size_t i = end; i < start; ++i)
                require(file[i] == std::byte{}, "Nonzero SF6 MMTR alignment padding.");
            end = start + region.size;
        }
        require(end == file.size(), "Unexpected data after SF6 MMTR sections.");
    }

    std::string label(std::uint64_t at, bool allow_empty = false)
    {
        const auto start = checked(at, 1);
        BinaryReader text(file.subspan(start, std::min<std::size_t>(boundary - start, 512)));
        std::string name;
        while (!text.eof())
        {
            const auto c = text.read_u8();
            if (!c)
            {
                require((allow_empty || !name.empty()) && name.size() <= names_left, "Invalid SF6 MMTR name.");
                names_left -= name.size();
                (void)section(at, name.size() + 1, Section::Name, 0, 1);
                return name;
            }
            require(c >= 32 && c <= 126, "Expected a printable ASCII MMTR name.");
            name.push_back(static_cast<char>(c));
        }
        throw std::runtime_error("Unterminated or oversized SF6 MMTR name.");
    }

    template<class T>
    void named(T& item, BinaryReader& reader, bool allow_empty = false)
    {
        const auto pointer = reader.read_u64();
        item.name = label(pointer, allow_empty);
        item.name_offset = static_cast<std::size_t>(pointer);
        item.name_hash = reader.read_u32();
        require(item.name_hash == detail::hash_ascii(item.name), "SF6 MMTR metadata name hash mismatch.");
    }

    void variables(Sf6Declaration& buffer, BinaryReader& metadata)
    {
        buffer.byte_size = metadata.read_u32();
        const auto count = metadata.read_u32();
        const auto link = metadata.read_u64();
        require(buffer.byte_size && count <= 4096 && (count != 0) == (link != 0),
                "Invalid SF6 MMTR constant buffer.");
        if (!count) return;
        charge(count);
        auto rows = section(link, count * 16, Section::Variables);
        buffer.variables_offset = static_cast<std::size_t>(link);
        buffer.variables.reserve(count);
        while (!rows.eof())
        {
            auto& field = buffer.variables.emplace_back();
            field.offset = buffer.variables_offset + rows.position();
            named(field, rows);
            field.byte_offset = rows.read_u16();
            field.raw_size = rows.read_u16();
            field.byte_size = field.raw_size;
            if (!field.raw_size)
            {
                require(!field.byte_offset && buffer.byte_size == 65536, "Invalid SF6 64 KiB variable.");
                field.byte_size = 65536;
            }
            require(field.byte_offset + field.byte_size <= buffer.byte_size,
                    "SF6 MMTR variable exceeds its constant buffer.");
        }
    }

    static bool valid_type(Sf6ResourceKind kind, std::uint8_t type)
    {
        switch (kind)
        {
        case Sf6ResourceKind::ConstantBuffer: return type == 0xff;
        case Sf6ResourceKind::Sampler: return type == 0;
        case Sf6ResourceKind::ShaderResource: return type <= 6 || type == 0x80;
        case Sf6ResourceKind::UnorderedAccess: return (type >= 12 && type <= 16) || type == 0x80;
        }
        return false;
    }

    void declarations(Sf6Program& program, BinaryReader& row)
    {
        constexpr std::size_t counts[]{246, 247, 252, 253, 254};
        row.seek(212);
        program.stage_bindings = row.read_u32();
        for (auto& kind : program.stage_counts)
            for (auto& stage : kind) stage = row.read_u8();
        std::uint32_t total = 0;
        for (unsigned kind = 0; kind < 5; ++kind)
        {
            row.seek(counts[kind]);
            const auto count = row.read_u8();
            row.seek(104 + kind * 16);
            const auto bindings = row.read_u64();
            const auto metadata = row.read_u64();
            std::array<std::uint8_t, 6> actual{};
            if (count)
            {
                require(kind < 4, "Unsupported optional SF6 MMTR resource class.");
                charge(count);
                auto slots = section(bindings, count * 8, Section::Binding, kind);
                auto names = section(metadata, count * (kind ? 16 : 32), Section::Metadata, kind);
                while (!slots.eof())
                {
                    auto& item = program.declarations.emplace_back();
                    item.kind = static_cast<Sf6ResourceKind>(kind);
                    item.binding_offset = static_cast<std::size_t>(bindings) + slots.position();
                    item.metadata_offset = static_cast<std::size_t>(metadata) + names.position();
                    for (auto& slot : item.slots) slot = slots.read_u8();
                    item.stage_mask = slots.read_u8();
                    item.type = slots.read_u8();
                    require(item.stage_mask <= 0x3f && valid_type(item.kind, item.type),
                            "Unknown SF6 MMTR resource type or stage mask.");
                    for (unsigned s = 0; s < actual.size(); ++s)
                        if (item.stage_mask & (1u << s))
                        {
                            ++actual[s];
                            ++total;
                        }
                    named(item, names, kind != 0);
                    require(!names.read_u32(), "Nonzero SF6 MMTR metadata reserved word.");
                    if (!kind) variables(item, names);
                }
            }
            else require(!bindings && !metadata, "Unexpected empty SF6 MMTR resource pointers.");
            require(actual == program.stage_counts[kind], "Inconsistent SF6 MMTR per-stage counts.");
        }
        require(total == program.stage_bindings, "Inconsistent SF6 MMTR stage binding total.");
    }

    void states(Sf6Program& program, BinaryReader& row)
    {
        constexpr std::size_t widths[]{8, 16, 36, 8};
        row.seek(64);
        for (unsigned kind = 0; kind < program.states.size(); ++kind)
        {
            const auto pointer = row.read_u64();
            if (!pointer) continue;
            const auto start = checked(pointer, widths[kind]);
            auto size = widths[kind];
            if (!kind)
            {
                BinaryReader input(file.subspan(start, 8));
                const auto count = input.read_u32();
                require(count <= 256 && !input.read_u32(), "Invalid SF6 MMTR input layout.");
                charge(count);
                size += count * 8;
            }
            auto body = section(pointer, size + 8, Section::State, kind);
            if (!kind)
            {
                body.skip(8);
                while (body.position() < size)
                {
                    require(body.read_u8() <= 17 && body.read_u8() <= 24, "Unknown SF6 MMTR input element.");
                    body.skip(6);
                }
            }
            body.seek(size);
            program.states[kind] = {start, size, body.read_u64()};
        }
        const auto pointer = row.read_u64();
        row.seek(248);
        const auto count = row.read_u32();
        require((pointer != 0) == (count != 0), "Invalid SF6 MMTR compact declaration pointer.");
        if (!count) return;
        charge(count);
        auto items = section(pointer, count * 4, Section::Compact, 0, 4);
        program.compact_offset = static_cast<std::size_t>(pointer);
        program.compact.reserve(count);
        while (!items.eof())
        {
            const auto word = items.read_u32();
            require(!(word & 0x100u) && (word >> 29) <= 3 && ((word >> 24) & 31u) <= 21,
                    "Invalid SF6 MMTR compact declaration.");
            program.compact.push_back(word);
        }
    }

    void payloads(Sf6Program& program, BinaryReader& row)
    {
        // Check the physical extent including the eight-byte runtime key.
        // Payloads may be shared across programs. Never interpret shader code.
        for (unsigned i = 0; i < program.payloads.size(); ++i)
        {
            row.seek(8 + 8 * i);
            const auto pointer = row.read_u64();
            row.seek(184 + 4 * i);
            const auto size = row.read_u32();
            if (!pointer && !size) continue;
            require(size && size <= file.size(), "Invalid SF6 MMTR payload length.");
            auto body = section(pointer, static_cast<std::size_t>(size) + 8, Section::Payload, 0, 1);
            body.seek(size);
            program.payloads[i] = {static_cast<std::size_t>(pointer), size, body.read_u64()};
        }
        row.seek(255);
        program.requirements = row.read_u8();
        require(!(program.requirements & ~0x9eu), "Unknown SF6 MMTR requirement flags.");
        for (auto& dim : program.group_size) dim = row.read_u16();
        program.topology = row.read_u16();
        const auto [x, y, z] = program.group_size;
        require(program.payloads.back().size ? x && y && z && !program.topology :
                !x && !y && !z && program.topology <= 41, "Invalid SF6 MMTR program dimensions.");
    }

public:
    explicit Reader(Bytes data) : file(data) {}

    Sf6MasterMaterial read(std::uint32_t suffix)
    {
        require(sf6_mmtr_version(suffix) && file.size() >= 16 && file.size() <= sf6_mmtr_limit,
                "Invalid SF6 MMTR version or file size.");
        BinaryReader header(file);
        require(header.read_u32() == 0x00464453 && header.read_u16() == 3, "Expected SF6 three-target SDF.");
        const auto count = header.read_u16();
        const auto start = header.read_u64();
        first = 16 + 3 * stride * count;
        require(count && count <= 1024 && first < start && start <= file.size(),
                "Invalid SF6 MMTR program directory.");
        boundary = static_cast<std::size_t>(start);
        Sf6MasterMaterial result{suffix, file.size(), boundary, {}};
        for (auto& target : result.targets)
        {
            target.reserve(count);
            for (unsigned index = 0; index < count; ++index)
            {
                auto& program = target.emplace_back();
                program.offset = header.position();
                BinaryReader row(header.read_bytes(stride));
                const auto name = row.read_u64();
                program.name = label(name);
                program.name_offset = static_cast<std::size_t>(name);
                require(program.name == result.targets.front()[index].name, "SF6 MMTR program order mismatch.");
                states(program, row);
                declarations(program, row);
                payloads(program, row);
            }
        }
        check_coverage();
        return result;
    }
};
} // namespace

Sf6MasterMaterial inspect_sf6_mmtr(Bytes file, std::uint32_t suffix)
{
    return Reader(file).read(suffix);
}
} // namespace reclone::resource
