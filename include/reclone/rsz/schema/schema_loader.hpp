#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "reclone/rsz/schema/schema_registry.hpp"

namespace reclone::rsz::schema
{

// Result status of an RSZ schema loading operation.
enum class SchemaLoadStatus
{
    Success,
    InvalidInput,
    FileOpenError,
    FileReadError,
    InvalidJson,
    InvalidSchema,
    DuplicateTypeId,
    DuplicateClassName,
    ParseError
};

// Options controlling schema ingestion.
struct SchemaLoadOptions
{
    // Reject fields whose serialized type token
    // is not recognized by REClone.
    //
    // When disabled, preserve the original token
    // and assign FieldKind::Unknown.
    bool reject_unknown_field_types = false;
};

// Diagnostic metadata for an unrecognized
// serialized RSZ field.
//
// Preserve the original schema information
// without guessing its binary representation.
struct UnknownFieldDiagnostic
{
    std::uint32_t class_type_id = 0;

    std::string class_name;

    std::size_t field_index = 0;

    std::string field_name;

    std::string type_name;

    std::string original_type_name;

    std::uint32_t size = 0;

    std::uint32_t alignment = 0;

    bool is_array = false;

    bool is_native = false;
};

// Statistics collected during schema ingestion.
struct SchemaLoadStatistics
{
    std::size_t class_count = 0;

    std::size_t field_count = 0;

    std::size_t unknown_field_count = 0;

    // Detailed metadata for each unrecognized
    // serialized field.
    std::vector<UnknownFieldDiagnostic> unknown_fields;
};

// Result returned by a schema loading operation.
struct SchemaLoadResult
{
    SchemaLoadStatus status =
        SchemaLoadStatus::InvalidInput;

    // Contains the completed registry only when
    // schema ingestion succeeds.
    std::optional<SchemaRegistry> registry;

    SchemaLoadStatistics statistics;

    // Human-readable diagnostic information.
    std::string error_message;

    [[nodiscard]]
    bool succeeded() const noexcept
    {
        return status == SchemaLoadStatus::Success
            && registry.has_value();
    }
};

// Loads game-specific RSZ JSON metadata into
// the independent REClone schema registry.
//
// Serialized type identifiers, CRC values,
// original type names and field ordering
// must be preserved.
//
// Each successful load produces a separate
// registry for the selected schema.
class SchemaLoader
{
public:

    // Load schema metadata directly from JSON text.
    [[nodiscard]]
    SchemaLoadResult load(
        std::string_view json_data,
        const SchemaLoadOptions& options = {}
    ) const;

    // Load schema metadata from a local JSON file.
    [[nodiscard]]
    SchemaLoadResult load_file(
        const std::filesystem::path& path,
        const SchemaLoadOptions& options = {}
    ) const;
};

} // namespace reclone::rsz::schema
