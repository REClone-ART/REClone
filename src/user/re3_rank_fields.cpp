#include "reclone/user/re3_rank_fields.hpp"

#include "reclone/core/binary_reader.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>

namespace reclone::user
{
namespace
{
using rsz::schema::ClassDefinition;
using rsz::schema::FieldDefinition;
using rsz::schema::SchemaRegistry;

constexpr std::uint32_t root_type = 0xea1ef438;
constexpr std::size_t max_rows = 32768; // includes counts, limits output amplification

// This allowlist is scoped to the six observed definitions. Only the
// pinned registry supplies the ordered fields, names and reference types.
bool supported(const ClassDefinition& type)
{
    switch (type.type_id)
    {
        case root_type:   return type.crc == 0x2e1d92af && type.fields.size() == 25;
        case 0x9bdb0389:  return type.crc == 0x115937d0 && type.fields.size() == 3;
        case 0xab850fe3:  return type.crc == 0x50cc7ace && type.fields.size() == 3;
        case 0x41feaec2:  return type.crc == 0xb19a5b36 && type.fields.size() == 5;
        case 0x697363b0:  return type.crc == 0x5861304c && type.fields.size() == 4;
        case 0x98a10f32:  return type.crc == 0x1f58e065 && type.fields.size() == 2;
        default:          return false;
    }
}

using Classes = std::vector<const ClassDefinition*>;

Classes check_layout(const Re3UserDocument& doc, const SchemaRegistry& registry)
{
    const auto& rsz = doc.rsz;
    if (rsz.header.version != 16 || doc.resources.count || doc.userdata.count ||
        rsz.header.userdata_count != 0 || !rsz.header.data_offset ||
        *rsz.header.data_offset > doc.rsz_size() ||
        doc.rsz_size() - *rsz.header.data_offset != rsz.data.size() ||
        (doc.rsz_offset() + *rsz.header.data_offset) % 4 != 0 ||
        rsz.object_table.size() != 1 || rsz.object_table[0] == 0 ||
        rsz.object_table[0] >= rsz.instances.size())
    {
        throw std::runtime_error("Unsupported RE3 rank container or payload origin.");
    }
    const auto root = rsz.object_table[0];
    Classes classes(rsz.instances.size(), nullptr);
    for (std::size_t i = 1; i < classes.size(); ++i)
    {
        const auto& row = rsz.instances[i];
        const auto* type = registry.find_by_id(row.type_id.value_or(0));
        if (!type || !supported(*type) || row.crc != type->crc ||
            (i == root) != (type->type_id == root_type))
        {
            throw std::runtime_error("Unsupported rank type, root or CRC at instance " +
                                     std::to_string(i));
        }
        classes[i] = type;
    }
    return classes;
}

class Walker
{
public:
    explicit Walker(const std::vector<std::uint8_t>& data)
        : reader_(std::as_bytes(std::span(data))) {}

    RankTrace run(const Classes& classes, std::size_t root)
    {
        for (instance_ = 1; instance_ < classes.size(); ++instance_)
        {
            const auto& fields = classes[instance_]->fields;
            for (ordinal_ = 0; ordinal_ < fields.size(); ++ordinal_)
            {
                observe(fields[ordinal_]);
            }
        }
        if (!reader_.eof())
        {
            throw std::runtime_error("Unexplained rank payload bytes at offset " +
                                     std::to_string(reader_.position()));
        }
        resolve_references(classes, root);
        return std::move(trace_);
    }

private:
    core::BinaryReader reader_;
    RankTrace trace_;
    std::size_t instance_ = 0;
    std::size_t ordinal_ = 0;

    [[noreturn]] void fail(const char* reason) const
    {
        throw std::runtime_error(std::string(reason) + " at instance " +
            std::to_string(instance_) + ", field " + std::to_string(ordinal_) +
            ", payload cursor " + std::to_string(reader_.position()));
    }

    RankObservation& read(const FieldDefinition& f, bool count,
                          std::optional<std::uint32_t> element = std::nullopt)
    {
        const auto width = count ? 4u : f.size;
        const auto alignment = count ? 4u : f.alignment;
        const auto gap = (alignment - reader_.position() % alignment) % alignment;
        if (reader_.remaining() < gap + width)
        {
            fail("Truncated rank field");
        }
        if (trace_.rows.size() >= max_rows)
        {
            fail("Rank trace exceeds row budget");
        }

        reader_.skip(gap);
        trace_.gap_bytes += gap;
        const auto start = reader_.position();
        const auto bits = width == 1 ? static_cast<std::uint32_t>(reader_.read_u8())
                                     : reader_.read_u32();
        auto& row = trace_.rows.emplace_back(RankObservation{
            instance_, ordinal_, element, f.name, count ? "count" : f.type_name,
            {}, start, gap, width, alignment, bits, bits
        });
        if (row.kind == "F32")
        {
            static_assert(std::numeric_limits<float>::is_iec559);
            row.value = std::bit_cast<float>(bits);
        }
        else if (row.kind == "S32")
        {
            row.value = std::bit_cast<std::int32_t>(bits);
        }
        else if (row.kind == "Bool")
        {
            if (bits > 1)
            {
                fail("Unsupported Bool byte");
            }
            row.value = bits != 0;
        }
        return row;
    }

    void observe(const FieldDefinition& f)
    {
        const auto& token = f.type_name;
        const bool scalar = token == "Bool" || token == "S32";
        if (f.is_native || (scalar && f.is_array) ||
            (!scalar && token != "F32" && token != "Object") ||
            f.size != (token == "Bool" ? 1u : 4u) || f.alignment != f.size)
        {
            fail("Unsupported rank descriptor");
        }
        ++trace_.field_count;
        if (!f.is_array)
        {
            read(f, false);
            return;
        }

        ++trace_.arrays;
        const auto count = read(f, true).bits;
        // Only four-byte array elements are admitted. The count already
        // ends on that alignment. An empty array consumes no element gap.
        if (count > reader_.remaining() / f.size || count > max_rows - trace_.rows.size())
        {
            fail("Rank array exceeds remaining bytes or row budget");
        }
        for (std::uint32_t i = 0; i < count; ++i)
        {
            read(f, false, i);
        }
    }

    void resolve_references(const Classes& classes, std::size_t root)
    {
        std::vector<bool> reached(classes.size(), false);
        reached[0] = reached[root] = true;
        for (auto& row : trace_.rows)
        {
            if (row.kind != "Object")
            {
                continue;
            }
            const auto target = row.bits;
            const auto& field = classes[row.instance]->fields[row.ordinal];
            if (row.instance != root || !target || target == root || target >= classes.size() ||
                classes[target]->name != field.original_type_name)
            {
                throw std::runtime_error("Invalid rank reference target " +
                    std::to_string(target) + " at payload offset " +
                    std::to_string(row.payload_offset));
            }
            row.target_type = classes[target]->name;
            reached[target] = true;
            ++trace_.references;
        }
        if (std::find(reached.begin(), reached.end(), false) != reached.end())
        {
            throw std::runtime_error("Unreferenced child outside the supported rank graph.");
        }
    }
};
} // namespace

RankTrace observe_rank_fields(const Re3UserDocument& doc, const SchemaRegistry& registry)
{
    const auto classes = check_layout(doc, registry);
    return Walker(doc.rsz.data).run(classes, doc.rsz.object_table.front());
}
} // namespace reclone::user
