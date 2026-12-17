#include "reclone/rsz/rsz_writer.hpp"

#include "reclone/rsz/rsz_reader.hpp"

#include <utility>

namespace reclone::rsz
{
RszWriteResult RszWriter::write(const RszDocument& document, const RszWriteOptions& options) const
{
    using Status = RszWriteStatus;
    if (document.header.version != 16 || document.header.layout != RszHeaderLayout::Standard ||
        (options.layout_override != RszHeaderLayout::Unknown &&
         options.layout_override != document.header.layout) || !options.preserve_unknown_data)
    {
        return {Status::UnsupportedLayout, std::nullopt,
                "Preservation requires standard RSZ v16 with retained original bytes."};
    }
    if (document.raw_data.empty() || document.raw_data.size() > 64u * 1024u * 1024u)
    {
        return {Status::InvalidDocument, std::nullopt, "Missing or oversized RSZ span."};
    }

    // Re-read before returning anything. Copying raw_data blindly would
    // silently discard changes made to the caller's logical document.
    RszReadOptions read_options;
    read_options.layout_hint = RszHeaderLayout::Standard;
    read_options.max_table_records = 65536;
    auto parsed = RszReader{}.read(document.raw_data, read_options);
    if (!parsed.succeeded())
    {
        return {Status::InvalidSection, std::nullopt, std::move(parsed.error_message)};
    }
    if (*parsed.document != document)
    {
        return {Status::InvalidDocument, std::nullopt,
                "Logical RSZ state differs from the retained bytes."};
    }
    return {Status::Success, std::move(parsed.document->raw_data), {}};
}
} // namespace reclone::rsz
