#include "reclone/user/re3_user_reader.hpp"

#include "reclone/core/binary_reader.hpp"
#include "../rsz/utf16_pool.hpp"

#include <utility>

namespace reclone::user
{
namespace
{
using Bytes = std::span<const std::uint8_t>;
using Status = UserReadStatus;

UserReadResult failure(Status status, std::string message)
{
    return {status, std::nullopt, std::move(message)};
}

// A zero pointer is admitted only for an absent table. A nonzero
// pointer, even for an empty table, must respect the section order.
bool fits(UserTable table, std::uint64_t stride, std::uint64_t limit)
{
    if (!table.file_offset)
    {
        return !table.count;
    }
    return table.file_offset >= Re3UserReader::header_size &&
           table.file_offset <= limit &&
           table.count <= (limit - table.file_offset) / stride;
}

bool valid_outer_paths(Bytes input, UserTable resources, UserTable userdata)
{
    const auto pool_start = userdata.file_offset
        ? userdata.file_offset + 16ull * userdata.count
        : resources.file_offset + 8ull * resources.count;
    rsz::detail::StringPool pool(input, static_cast<std::size_t>(pool_start), input.size());
    core::BinaryReader reader(std::as_bytes(input));
    reader.seek(static_cast<std::size_t>(resources.file_offset));
    for (std::uint32_t i = 0; i < resources.count; ++i)
    {
        // Only handle the common representation where REasy's reserved
        // upper word is zero and REE-Lib's 64-bit offset agrees.
        if (!pool.accepts(reader.read_u64()))
        {
            return false;
        }
    }

    reader.seek(static_cast<std::size_t>(userdata.file_offset));
    for (std::uint32_t i = 0; i < userdata.count; ++i)
    {
        reader.skip(8); // two opaque 32-bit words
        if (!pool.accepts(reader.read_u64()))
        {
            return false;
        }
    }
    return true;
}

} // namespace

UserReadResult Re3UserReader::read(Bytes input) const
{
    if (input.size() > max_file_bytes)
    {
        return failure(Status::LimitExceeded, "USER exceeds the file size budget.");
    }
    if (input.size() < header_size)
    {
        return failure(Status::InvalidHeader, "Truncated USER.2 envelope.");
    }

    core::BinaryReader outer(std::as_bytes(input));
    if (outer.read_u32() != 0x00525355)
    {
        return failure(Status::InvalidHeader, "Expected USR signature at file offset 0.");
    }

    Re3UserDocument document;
    document.resources.count = outer.read_u32();
    document.userdata.count = outer.read_u32();
    document.info_count = outer.read_u32();
    document.resources.file_offset = outer.read_u64();
    document.userdata.file_offset = outer.read_u64();
    const auto base = outer.read_u64();
    document.reserved = outer.read_u64();

    if (document.info_count != 0)
    {
        return failure(Status::UnsupportedLayout, "Unsupported nonzero USER info count.");
    }
    if (document.resources.count > max_table_records ||
        document.userdata.count > max_table_records)
    {
        return failure(Status::LimitExceeded, "USER table exceeds the record budget.");
    }
    if (base < header_size || base > input.size() || input.size() - base < 48)
    {
        return failure(Status::InvalidSection, "Invalid RSZ extent at USER offset 0x20.");
    }
    const auto resource_limit = document.userdata.file_offset ? document.userdata.file_offset : base;
    if (!fits(document.userdata, 16, base) || !fits(document.resources, 8, resource_limit))
    {
        return failure(Status::InvalidSection, "Invalid USER table order or extent.");
    }

    const auto offset = static_cast<std::size_t>(base);
    const auto prefix = input.first(offset);
    if (!valid_outer_paths(prefix, document.resources, document.userdata))
    {
        return failure(Status::InvalidSection, "Invalid or unsupported USER path span.");
    }

    // One standalone input. Follow the declared base exactly, including
    // unaligned starts. The opaque data region extends to the supplied EOF.
    const auto inner = input.subspan(offset);
    auto parsed = rsz::read_re3_v16(inner);
    if (!parsed.succeeded())
    {
        Status status = Status::InvalidRsz;
        switch (parsed.status)
        {
            case rsz::RszReadStatus::LimitExceeded: status = Status::LimitExceeded; break;
            case rsz::RszReadStatus::UnsupportedLayout: status = Status::UnsupportedLayout; break;
            case rsz::RszReadStatus::InvalidSection: status = Status::InvalidSection; break;
            default: break;
        }
        return failure(status, std::move(parsed.error_message));
    }
    document.rsz = std::move(*parsed.document);
    document.prefix.assign(prefix.begin(), prefix.end());
    return {Status::Success, std::move(document), {}};
}

} // namespace reclone::user
