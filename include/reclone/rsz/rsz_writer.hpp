
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "reclone/rsz/rsz_document.hpp"

namespace reclone::rsz
{

enum class RszWriteStatus
{
    Success,
    InvalidDocument,
    UnsupportedLayout,
    InvalidSection,
    WriteError
};

// Options controlling RSZ serialization.
struct RszWriteOptions
{
    // Optional layout override.
    // Unknown means use the layout stored in the document.
    RszHeaderLayout layout_override = RszHeaderLayout::Unknown;

    // Preserve unrecognized data whenever possible.
    bool preserve_unknown_data = true;
};

// Result returned by an RSZ write operation.
struct RszWriteResult
{
    RszWriteStatus status = RszWriteStatus::WriteError;

    std::optional<std::vector<std::uint8_t>> data;

    std::string error_message;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return status == RszWriteStatus::Success
            && data.has_value();
    }
};

// The writer supports only verbatim preservation of a standard v16 span.
// All decoded members must agree with the retained bytes. This check
// cannot authenticate the original bytes. Callers must do that separately.
class RszWriter
{
public:
    [[nodiscard]] RszWriteResult write(
        const RszDocument& document,
        const RszWriteOptions& options = {}
    ) const;
};

} // namespace reclone::rsz
