
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "reclone/rsz/schema/field_definition.hpp"

namespace reclone::rsz::schema
{

// Describes a serialized RE Engine class.
//
// A class definition contains the metadata required to interpret
// instances of that class inside an RSZ resource.
struct ClassDefinition
{
    // Numeric identifier used by the RSZ schema.
    std::uint32_t type_id = 0;

    // CRC associated with the class definition.
    std::uint32_t crc = 0;

    // Fully qualified class name.
    // Example: "via.GameObject".
    std::string name;

    // Parent class name, when known.
    // Example: "System.Object".
    std::string parent_name;

    // Indicates whether the class is marked as native.
    bool is_native = false;

    // Fields in their original schema order.
    //
    // Field order is important for binary serialization.
    std::vector<FieldDefinition> fields;
};

} // namespace reclone::rsz::schema
