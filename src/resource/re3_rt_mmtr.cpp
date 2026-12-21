#include "reclone/resource/re3_rt_mmtr.hpp"
#include "reclone/core/binary_reader.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
using Bytes = std::span<const std::byte>;
using core::BinaryReader;
using Kind = RtShaderPayload::Kind;
constexpr std::size_t row_size = 264;

void require(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

std::string name_at(Bytes data)
{
    BinaryReader reader(data.first(std::min<std::size_t>(1024, data.size())));
    std::string name;
    while (!reader.eof())
    {
        const auto c = reader.read_u8();
        if (!c && !name.empty()) return name;
        require(c >= 32 && c <= 126, "Invalid MMTR name.");
        name.push_back(static_cast<char>(c));
    }
    throw std::runtime_error("Unterminated MMTR name.");
}

void check_dxbc(Bytes data, RtShaderPayload& payload)
{
    BinaryReader reader(data);
    require(reader.read_string(4) == "DXBC", "Expected MMTR DXBC container.");
    reader.skip(16);
    require(reader.read_u32() == 1 && reader.read_u32() == data.size(), "Invalid DXBC header.");
    payload.chunks = reader.read_u32();
    require(payload.chunks <= reader.remaining() / 4, "Invalid DXBC chunk count.");
    std::size_t end = 32 + 4 * payload.chunks;
    for (std::uint32_t i = 0; i < payload.chunks; ++i)
    {
        const auto offset = reader.read_u32();
        require(offset >= end && offset <= data.size() - 8, "Invalid DXBC chunk offset.");
        BinaryReader chunk(data.subspan(offset));
        chunk.skip(4);
        const auto size = chunk.read_u32();
        require(size <= chunk.remaining(), "Invalid DXBC chunk length.");
        end = offset + 8 + size;
    }
}

void check_spirv(Bytes data, RtShaderPayload& payload)
{
    BinaryReader wrapper(data);
    const auto size = wrapper.read_u32();
    require(size >= 20 && size % 4 == 0 && size < wrapper.remaining(), "Invalid SPIR-V module span.");
    BinaryReader module(wrapper.read_bytes(size));
    const auto suffix = data.subspan(wrapper.position());
    payload.entry_point = name_at(suffix);
    require(suffix.size() == payload.entry_point.size() + 1, "Invalid SPIR-V entry suffix.");
    require(module.read_u32() == 0x07230203 && module.read_u32() == 0x10000, "Expected SPIR-V 1.0.");
    module.skip(4);
    const auto bound = module.read_u32();
    require(bound && !module.read_u32(), "Invalid SPIR-V header.");
    bool found = false;
    while (!module.eof())
    {
        const auto opcode = module.read_u16();
        const auto words = module.read_u16();
        require(words && words - 1u <= module.remaining() / 4, "Invalid SPIR-V instruction length.");
        BinaryReader operands(module.read_bytes((words - 1u) * 4));
        ++payload.instructions;
        if (opcode != 15) continue; // OpEntryPoint
        const auto model = operands.read_u32();
        const auto id = operands.read_u32();
        const auto name = name_at(operands.read_bytes(operands.remaining()));
        require(id && id < bound, "Invalid SPIR-V entry point ID.");
        if (name == payload.entry_point)
        {
            require(!found && model == payload.execution_model.value(), "Unexpected SPIR-V execution model.");
            found = true;
        }
    }
    require(found, "Unmatched SPIR-V entry point.");
}

// Names and metadata tables can repeat. The same 16-byte resource table can
// appear under two roles. Keep the role on the referencing row.
class Directory
{
    Bytes file;
    std::size_t first;
    RtMasterMaterial result{};
    std::map<std::size_t, std::size_t> names, tables, payloads;
    std::size_t name_budget = 4u << 20;
    std::size_t entry_budget = 65536;

    std::string name(std::uint64_t at)
    {
        require(at >= first && at < result.data_offset, "MMTR name outside metadata.");
        const auto offset = static_cast<std::size_t>(at);
        auto text = name_at(file.subspan(offset, result.data_offset - offset));
        require(text.size() <= name_budget, "MMTR name budget exceeded.");
        name_budget -= text.size();
        names.emplace(offset, text.size() + 1);
        return text;
    }

    std::size_t table(std::uint64_t at, std::size_t count, std::size_t stride)
    {
        require(count && at >= first && at < result.data_offset &&
                    count <= (result.data_offset - at) / stride, "Invalid MMTR resource table.");
        const auto offset = static_cast<std::size_t>(at);
        auto [it, added] = tables.emplace(offset, result.tables.size());
        if (added)
        {
            require(count <= entry_budget, "MMTR resource budget exceeded.");
            entry_budget -= count;
            RtShaderTable group{offset, stride, {}};
            BinaryReader rows(file.subspan(offset, count * stride));
            while (!rows.eof())
            {
                group.entries.push_back({name(rows.read_u64()), rows.read_u32()});
                require(rows.read_u32() == 0, "Unsupported MMTR resource metadata.");
                rows.skip(stride - 16);
            }
            result.tables.push_back(std::move(group));
        }
        const auto& group = result.tables[it->second];
        require(group.stride == stride && group.entries.size() == count, "Conflicting MMTR resource alias.");
        return it->second;
    }

    std::size_t payload(std::uint64_t at, std::uint32_t size, std::size_t target, unsigned slot)
    {
        require(size && at >= result.data_offset && at < file.size() && size <= file.size() - at,
                "Invalid MMTR payload range.");
        const auto offset = static_cast<std::size_t>(at);
        const auto kind = target < 4 ? Kind::dxbc : slot ? Kind::spirv : Kind::signature;
        std::optional<unsigned> model;
        if (kind == Kind::spirv) model = slot - 1;
        auto [it, added] = payloads.emplace(offset, result.payloads.size());
        if (added) result.payloads.push_back({kind, offset, size, 0, model, {}, 0});
        const auto& item = result.payloads[it->second];
        require(item.size == size && item.kind == kind && item.execution_model == model,
                "Conflicting MMTR payload alias.");
        return it->second;
    }

    void validate()
    {
        for (const auto& [offset, index] : tables)
        {
            const auto& group = result.tables[index];
            require(names.emplace(offset, group.stride * group.entries.size()).second,
                    "MMTR resource overlaps a name.");
        }
        auto end = first;
        for (const auto& [offset, length] : names)
        {
            require(offset >= end, "Overlapping MMTR metadata.");
            end = offset + length;
        }

        // Validate each distinct payload once, in physical order. Reject gaps,
        // partial overlaps and unreferenced tails before accepting the directory.
        end = result.data_offset;
        for (const auto& [offset, index] : payloads)
        {
            require(offset == end, "Gap or overlap in MMTR payloads.");
            auto& item = result.payloads[index];
            const auto data = file.subspan(offset, item.size);
            if (item.kind == Kind::dxbc) check_dxbc(data, item);
            if (item.kind == Kind::spirv) check_spirv(data, item);
            end += item.size;
        }
        require(end == file.size(), "Unreferenced MMTR tail.");
    }

public:
    explicit Directory(Bytes data) : file(data), first(0) {}

    RtMasterMaterial read()
    {
        require(file.size() <= 32u << 20, "MMTR file too large.");
        BinaryReader reader(file);
        require(reader.read_string(4) == std::string("SDF\0", 4) &&
                    reader.read_u16() == result.targets.size(), "Expected five MMTR targets.");
        const auto count = reader.read_u16();
        const auto start = reader.read_u64();
        first = 16 + result.targets.size() * count * row_size;
        require(count && count <= 4096 && first < start && start < file.size(), "Invalid MMTR directory.");
        result.data_offset = static_cast<std::size_t>(start);
        std::vector<std::uint64_t> offsets;
        for (std::size_t t = 0; t < result.targets.size(); ++t)
        {
            for (unsigned i = 0; i < count; ++i)
            {
                BinaryReader row(reader.read_bytes(row_size));
                const auto at = row.read_u64();
                if (t == 0)
                {
                    offsets.push_back(at);
                    result.programs.push_back(name(at));
                }
                else require(at == offsets[i], "MMTR program order mismatch.");

                auto& program = result.targets[t].emplace_back();
                for (unsigned slot = 0; slot < program.payloads.size(); ++slot)
                {
                    row.seek(8 + slot * 8);
                    const auto ptr = row.read_u64();
                    row.seek(184 + slot * 4);
                    const auto size = row.read_u32();
                    if (ptr || size) program.payloads[slot] = payload(ptr, size, t, slot);
                }
                constexpr unsigned counts[]{246, 247, 252, 253, 254};
                for (unsigned k = 0; k < program.tables.size(); ++k)
                {
                    row.seek(112 + k * 16);
                    const auto ptr = row.read_u64();
                    row.seek(counts[k]);
                    const auto n = row.read_u8();
                    if (ptr || n) program.tables[k] = table(ptr, n, k ? 16 : 32);
                }
            }
        }
        validate();
        return std::move(result);
    }
};
} // namespace

RtMasterMaterial read_re3_rt_mmtr(Bytes file)
{
    return Directory(file).read();
}
} // namespace reclone::resource
