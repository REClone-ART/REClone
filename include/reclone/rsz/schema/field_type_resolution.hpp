#pragma once

#include <cstdint>
#include <optional>

#include "reclone/rsz/schema/field_definition.hpp"

namespace reclone::rsz::schema
{

// Describes the evidence available for interpreting
// a serialized RSZ field type.
//
// Recognition of a metadata token does not establish
// the actual binary representation of the field.

enum class FieldTypeResolutionStatus : std::uint8_t
{
    // No reliable interpretation is available.
    Unresolved = 0,

    // The reported serialized token is recognized,
    // but its binary representation is not verified.
    ReportedOnly,

    // A schema-specific correction is supported
    // by metadata observations.
    CandidateCorrection,

    // Available metadata is inconsistent and
    // does not support a reliable interpretation.
    ConflictingMetadata,

    // Generic data without a sufficiently
    // established semantic representation.
    OpaqueData
};

// Stores the result of interpreting field metadata.
//
// Original serialized tokens, engine type names,
// sizes and alignment remain in FieldDefinition.
//
// Candidate interpretations must not overwrite
// the original metadata.

struct FieldTypeResolution
{
    // Field kind obtained from the reported
    // serialized type token.
    FieldKind reported_kind = FieldKind::Unknown;

    // Proposed field kind when a schema-specific
    // correction is supported by available evidence.
    //
    // This is not a verified binary decoding type.
    std::optional<FieldKind> candidate_kind;

    FieldTypeResolutionStatus status =
        FieldTypeResolutionStatus::Unresolved;

    // Indicates whether the original serialized
    // token was recognized.
    [[nodiscard]]
    constexpr bool has_recognized_token() const noexcept
    {
        return reported_kind != FieldKind::Unknown;
    }

    // Indicates whether a candidate correction
    // is available for further investigation.
    [[nodiscard]]
    constexpr bool has_candidate_correction() const noexcept
    {
        return status ==
            FieldTypeResolutionStatus::CandidateCorrection
            && candidate_kind.has_value()
            && *candidate_kind != FieldKind::Unknown;
    }

    // Indicates whether the field requires
    // additional semantic type investigation.
    //
    // Even ReportedOnly fields still require
    // binary layout verification before decoding.
    [[nodiscard]]
    constexpr bool requires_type_research() const noexcept
    {
        return status !=
            FieldTypeResolutionStatus::ReportedOnly;
    }

    [[nodiscard]]
    constexpr bool is_opaque() const noexcept
    {
        return status ==
            FieldTypeResolutionStatus::OpaqueData;
    }
};

} // namespace reclone::rsz::schema
