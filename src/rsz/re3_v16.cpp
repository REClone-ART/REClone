#include "reclone/rsz/re3_v16.hpp"
#include "reclone/core/binary_reader.hpp"
#include "utf16_pool.hpp"

namespace reclone::rsz
{
namespace
{
using Bytes = std::span<const std::uint8_t>;

bool valid_inner_userdata(Bytes inner, const rsz::RszDocument& document)
{
    const auto& header = document.header;
    const auto count = *header.userdata_count;
    const auto start = static_cast<std::size_t>(*header.userdata_info_offset);
    detail::StringPool pool(inner, start + 16ull * count, static_cast<std::size_t>(*header.data_offset));
    core::BinaryReader reader(std::as_bytes(inner));
    reader.seek(start);
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto instance = reader.read_u32();
        reader.skip(4); // uninterpreted second word
        if (instance == 0 || instance >= document.instances.size() ||
            !pool.accepts(reader.read_u64()))
        {
            return false;
        }
    }
    return true;
}
} // namespace

RszReadResult read_re3_v16(Bytes bytes)
{
    using Status = RszReadStatus;
    if (bytes.size() > re3_file_limit)
    {
        return {Status::LimitExceeded, {}, "RSZ exceeds the RE3 file budget."};
    }
    core::BinaryReader probe(std::as_bytes(bytes));
    if (bytes.size() < 48 || probe.read_u32() != 0x005a5352)
    {
        return {Status::InvalidHeader, {}, "Missing RSZ header at the declared offset."};
    }
    if (probe.read_u32() != 16)
    {
        return {Status::UnsupportedLayout, {}, "This RE3 profile requires RSZ v16."};
    }
    RszReadOptions options;
    options.layout_hint = RszHeaderLayout::Standard;
    options.max_table_records = re3_table_limit;
    auto parsed = RszReader{}.read(bytes, options);
    if (!parsed.succeeded())
    {
        return parsed;
    }

    const auto& doc = *parsed.document;
    for (std::size_t i = 0; i < doc.instances.size(); ++i)
    {
        const auto& row = doc.instances[i];
        if (i == 0 ? (*row.type_id != 0 || *row.crc != 0) : *row.type_id == 0)
        {
            return {Status::UnsupportedLayout, {}, "Unexpected RSZ null instance layout."};
        }
    }
    for (const auto index : doc.object_table)
    {
        if (index == 0)
        {
            return {Status::UnsupportedLayout, {}, "Unsupported null RSZ object."};
        }
    }
    if (!valid_inner_userdata(bytes, doc))
    {
        return {Status::InvalidSection, {}, "Invalid RSZ UserData instance or path span."};
    }
    return parsed;
}
} // namespace reclone::rsz
