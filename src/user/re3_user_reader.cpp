#include "reclone/user/re3_user_reader.hpp"

#include "reclone/core/binary_reader.hpp"
#include "reclone/rsz/rsz_reader.hpp"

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

// Check a path's storage without decoding text. Each start must have a
// two-byte zero terminator on its own code-unit boundary within the pool.
// Cache the last terminator for each parity to bound work on aliased paths.
class StringPool
{
public:
    StringPool(Bytes bytes, std::size_t start, std::size_t end)
        : bytes_(bytes), start_(start), end_(end) {}

    bool accepts(std::uint64_t offset)
    {
        if (offset == 0)
        {
            return true; // absent path, as handled by REasy
        }
        if (offset < start_ || offset >= end_)
        {
            return false;
        }
        auto& last = last_zero_[offset % 2];
        if (!last)
        {
            last = 0;
            for (auto cursor = end_; cursor >= start_ + 2; --cursor)
            {
                const auto i = cursor - 2;
                if (i % 2 == offset % 2 && bytes_[i] == 0 && bytes_[i + 1] == 0)
                {
                    last = i;
                    break;
                }
            }
        }
        return offset <= *last;
    }

private:
    Bytes bytes_;
    std::size_t start_;
    std::size_t end_;
    std::optional<std::size_t> last_zero_[2];
};

bool valid_outer_paths(Bytes input, UserTable resources, UserTable userdata)
{
    const auto pool_start = userdata.file_offset
        ? userdata.file_offset + 16ull * userdata.count
        : resources.file_offset + 8ull * resources.count;
    StringPool pool(input, static_cast<std::size_t>(pool_start), input.size());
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

bool valid_inner_userdata(Bytes inner, const rsz::RszDocument& document)
{
    const auto& header = document.header;
    const auto count = *header.userdata_count;
    const auto start = static_cast<std::size_t>(*header.userdata_info_offset);
    StringPool pool(inner, start + 16ull * count, static_cast<std::size_t>(*header.data_offset));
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
    core::BinaryReader probe(std::as_bytes(inner));
    if (probe.read_u32() != 0x005a5352)
    {
        return failure(Status::InvalidRsz, "Missing RSZ signature at the declared offset.");
    }
    if (probe.read_u32() != 16)
    {
        return failure(Status::UnsupportedLayout, "This USER.2 profile requires RSZ v16.");
    }
    rsz::RszReadOptions options;
    options.layout_hint = rsz::RszHeaderLayout::Standard;
    options.max_table_records = max_table_records;
    auto parsed = rsz::RszReader{}.read(inner, options);
    if (!parsed.succeeded())
    {
        return failure(parsed.status == rsz::RszReadStatus::LimitExceeded
            ? Status::LimitExceeded : Status::InvalidRsz, std::move(parsed.error_message));
    }

    auto& rsz = *parsed.document;
    for (std::size_t i = 0; i < rsz.instances.size(); ++i)
    {
        const auto& row = rsz.instances[i];
        if (i == 0 ? (*row.type_id != 0 || *row.crc != 0) : *row.type_id == 0)
        {
            return failure(Status::UnsupportedLayout, "Unexpected RSZ null instance layout.");
        }
    }
    for (const auto root : rsz.object_table)
    {
        if (root == 0)
        {
            return failure(Status::UnsupportedLayout, "Unsupported null USER root.");
        }
    }
    if (!valid_inner_userdata(inner, rsz))
    {
        return failure(Status::InvalidSection, "Invalid RSZ UserData instance or path span.");
    }

    document.rsz = std::move(rsz);
    document.prefix.assign(prefix.begin(), prefix.end());
    return {Status::Success, std::move(document), {}};
}

} // namespace reclone::user
