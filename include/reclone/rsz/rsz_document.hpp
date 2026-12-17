
#pragma once

#include <cstdint>
#include <vector>

#include "reclone/rsz/rsz_header.hpp"
#include "reclone/rsz/rsz_instance_info.hpp"

namespace reclone::rsz
{

// Logical representation of an RSZ document.
//
// This model is independent of the binary reader and writer.
// It provides a common container for RSZ data across supported
// game-specific layouts.
struct RszDocument
{
    // Header metadata.
    RszHeader header;

    // Maps object-table entries to instance indices.
    std::vector<std::uint32_t> object_table;

    // Serialized instance information records.
    std::vector<RszInstanceInfo> instances;

    // Serialized RSZ data section.
    // Its internal structure will be interpreted by the parser
    // using schema and game-version information.
    std::vector<std::uint8_t> data;

    // Preserved bytes that have not yet been interpreted.
    std::vector<std::uint8_t> raw_data;

    bool operator==(const RszDocument&) const = default;
};

} // namespace reclone::rsz
