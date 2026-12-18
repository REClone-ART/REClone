#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "reclone/rsz/schema/schema_registry.hpp"
#include "reclone/rsz/schema/schema_profile.hpp"
#include "reclone/rsz/schema/field_type_resolution.hpp"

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


// A document format describes the input grammar. It does not
// authenticate a repository, version, game or build.
enum class SchemaFormat
{
    ReRsz,
    Reasy
};

// Producer flags are assertions from the document, never proof of coverage.
struct ReasyMetadata
{
    bool complete = false;
    bool resources_identified = false;
};

// Options controlling schema ingestion.

struct SchemaLoadOptions
{
    // Reject fields whose reported serialized
    // type token is not recognized by REClone.
    //
    // Strict token recognition does not establish
    // semantic correctness or binary compatibility.

    bool reject_unknown_field_types = false;

    // Explicitly selected schema source profile.
    //
    // Unspecified disables profile-specific
    // candidate corrections.
    //
    // Selecting a profile does not independently
    // verify the provenance or checksum of the input.

    SchemaProfile profile =
        SchemaProfile::Unspecified;

    SchemaFormat format = SchemaFormat::ReRsz;

    // Accept the legacy comment header and keep ambiguous names by ID.
    // Requires explicit REasy format. Strict token checks remain independent.
    bool reasy_research = false;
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


// Diagnostic identifying a field that requires
// additional semantic type investigation.
//
// The class identifier and field index reference
// the original metadata in the loaded registry.
//
// Do not duplicate or modify that metadata.

struct FieldResolutionDiagnostic
{
    std::uint32_t class_type_id = 0;

    std::size_t field_index = 0;

    FieldTypeResolution resolution;
};


// Statistics describing metadata interpretation.
//
// Each field belongs to exactly one resolution
// status category.
//
// These counts describe metadata interpretation,
// not successful binary field decoding.

struct FieldResolutionStatistics
{
    std::size_t reported_only_count = 0;

    std::size_t candidate_correction_count = 0;

    std::size_t conflicting_metadata_count = 0;

    std::size_t opaque_data_count = 0;

    std::size_t unresolved_count = 0;

    // Return the total number of classified fields.

    [[nodiscard]]
    constexpr std::size_t total_count() const noexcept
    {
        return reported_only_count
            + candidate_correction_count
            + conflicting_metadata_count
            + opaque_data_count
            + unresolved_count;
    }

    // Return the number of fields that require
    // additional semantic type investigation.
    //
    // Reported-only fields still require binary
    // layout verification before decoding.

    [[nodiscard]]
    constexpr std::size_t
    requires_type_research_count() const noexcept
    {
        return candidate_correction_count
            + conflicting_metadata_count
            + opaque_data_count
            + unresolved_count;
    }
};


// A repeated label is diagnostic only. Field identity includes the ordinal.
struct RepeatedFieldName
{
    std::uint32_t class_type_id;
    std::size_t first;
    std::size_t repeated;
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

    // Classification of all serialized fields.

    FieldResolutionStatistics resolution;

    // Detailed diagnostics for candidate corrections,
    // conflicting metadata and unresolved fields.
    //
    // Opaque Data fields are counted separately
    // without generating a diagnostic for every
    // occurrence.
    //
    // Reported-only fields require no additional
    // resolution diagnostic.

    std::vector<FieldResolutionDiagnostic>
        resolution_diagnostics;

    ParentSummary parents;
    std::vector<RepeatedFieldName> repeated_field_names;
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

    // Profile selected for metadata interpretation.
    //
    // This identifies the selected profile, not
    // independently verified schema provenance.

    SchemaProfile profile =
        SchemaProfile::Unspecified;

    SchemaFormat format = SchemaFormat::ReRsz;

    // Some REasy revisions have no metadata member.
    std::optional<ReasyMetadata> reasy_metadata;
    std::optional<std::string> reasy_comment;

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
//
// Profile-aware interpretation must remain
// separate from the original field metadata.
//
// Candidate corrections must never be treated
// as verified binary decoding instructions.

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
