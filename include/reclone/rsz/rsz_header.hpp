
#pragma once

#include <cstdint>
#include <optional>

namespace reclone::rsz
{

// Identifies the known RSZ header layout families.
// The actual layout must be selected using game/version information
// and validated against the input data.
enum class RszHeaderLayout
{
    Unknown,
    Re7NonRt,
    Standard
};

// Logical representation of an RSZ header.
//
// This is NOT a directly mapped binary structure.
// Binary parsing will be implemented separately so that different
// game versions can be handled without relying on C++ struct packing.
struct RszHeader
{
    RszHeaderLayout layout = RszHeaderLayout::Unknown;

    // Header version and size.
    std::uint32_t version = 0;
    std::uint32_t header_size = 0;

    // Serialized object and instance information.
    std::uint32_t object_count = 0;
    std::uint32_t instance_count = 0;

    // Some layouts may contain additional UserData information.
    std::optional<std::uint32_t> userdata_count;

    // Logical offsets within the RSZ data.
    std::optional<std::uint64_t> object_table_offset;
    std::optional<std::uint64_t> instance_info_offset;
    std::optional<std::uint64_t> userdata_info_offset;
    std::optional<std::uint64_t> data_offset;

    // Preserved header flags or reserved data when understood
    // by a particular game/version profile.
    std::optional<std::uint32_t> flags;

    bool operator==(const RszHeader&) const = default;
};

} // namespace reclone::rsz
