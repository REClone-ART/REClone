
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace reclone::rsz
{

// Logical representation of one RSZ instance information record.
//
// Field availability and binary ordering can vary between layouts.
// The binary reader will interpret records using a selected game profile.
struct RszInstanceInfo
{
    // Index of the serialized class/type definition.
    std::optional<std::uint32_t> type_id;

    // Class checksum or CRC when provided by the format layout.
    std::optional<std::uint32_t> crc;

    // Optional reference to associated UserData information.
    std::optional<std::uint32_t> userdata_index;

    // Original record bytes or unrecognized fields.
    // Preserved for formats whose complete record structure
    // has not yet been interpreted.
    std::vector<std::uint8_t> raw_data;

    bool operator==(const RszInstanceInfo&) const = default;
};

} // namespace reclone::rsz
