#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "reclone/rsz/re3_v16.hpp"

namespace reclone::user
{

struct UserTable
{
    std::uint32_t count = 0;
    std::uint64_t file_offset = 0;
};

struct Re3UserDocument
{
    UserTable resources;
    UserTable userdata;
    std::uint32_t info_count = 0;
    std::uint64_t reserved = 0;

    // These two owned, contiguous regions reconstruct the input verbatim.
    // RSZ header offsets are relative to the beginning of rsz.raw_data.
    std::vector<std::uint8_t> prefix;
    rsz::RszDocument rsz;

    [[nodiscard]] std::size_t rsz_offset() const noexcept { return prefix.size(); }
    [[nodiscard]] std::size_t rsz_size() const noexcept { return rsz.raw_data.size(); }
};

enum class UserReadStatus
{
    Success,
    InvalidHeader,
    UnsupportedLayout,
    InvalidSection,
    LimitExceeded,
    InvalidRsz
};

struct UserReadResult
{
    UserReadStatus status;
    std::optional<Re3UserDocument> document;
    std::string error_message;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return status == UserReadStatus::Success && document.has_value();
    }
};

// Explicit RE3 non-RT USER.2 layout selection. Neither the file extension
// nor structural success authenticates the originating game or build.
class Re3UserReader
{
public:
    // Operational limits of this inspector, independent of format capacity.
    static constexpr std::size_t max_file_bytes = rsz::re3_file_limit;
    static constexpr std::uint32_t max_table_records = rsz::re3_table_limit;
    static constexpr std::size_t header_size = 48;

    [[nodiscard]] UserReadResult read(std::span<const std::uint8_t> input) const;
};

} // namespace reclone::user
