
#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>

#include "reclone/rsz/rsz_document.hpp"

namespace reclone::rsz
{

enum class RszReadStatus
{
    Success,
    InvalidInput,
    UnsupportedLayout,
    InvalidHeader,
    InvalidSection,
    TruncatedData,
    ParseError,
    LimitExceeded
};

// Options controlling RSZ reading.
struct RszReadOptions
{
    // Optional layout hint supplied by a game/version profile.
    // Unknown means that the reader must determine whether
    // the layout can be identified safely.
    RszHeaderLayout layout_hint = RszHeaderLayout::Unknown;

    // Preserve unrecognized data where possible.
    bool preserve_unknown_data = true;

    // Per-table allocation budget. Existing callers retain the original limit.
    std::uint32_t max_table_records = (std::numeric_limits<std::uint32_t>::max)();
};

// Result returned by an RSZ read operation.
struct RszReadResult
{
    RszReadStatus status = RszReadStatus::InvalidInput;

    std::optional<RszDocument> document;

    std::string error_message;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return status == RszReadStatus::Success
            && document.has_value();
    }
};

// Interface for reading RSZ binary data into an RszDocument.
class RszReader
{
public:
    [[nodiscard]] RszReadResult read(
        std::span<const std::uint8_t> data,
        const RszReadOptions& options = {}
    ) const;
};

} // namespace reclone::rsz
