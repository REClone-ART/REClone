#pragma once

#include <string_view>

#include "reclone/rsz/schema/field_definition.hpp"
#include "reclone/rsz/schema/field_type_resolution.hpp"
#include "reclone/rsz/schema/schema_profile.hpp"

namespace reclone::rsz::schema
{

// Converts a reported serialized type token into
// REClone's independent field kind representation.
//
// This operation recognizes metadata identifiers
// only. It does not establish a binary layout.
//
// Unknown tokens return FieldKind::Unknown.

[[nodiscard]]
FieldKind identify_reported_field_kind(
    std::string_view type_name
) noexcept;


// Resolves field metadata using an explicitly
// selected schema source profile.
//
// Resolution must preserve the original:
//
// - Serialized type token
// - Original engine type name
// - Field size
// - Field alignment
// - Array flag
// - Native flag
//
// Candidate corrections are metadata-based
// interpretations, not verified binary layouts.
//
// No profile-specific corrections may be applied
// when the schema profile is unspecified.

class FieldTypeResolver
{
public:

    explicit constexpr FieldTypeResolver(
        SchemaProfile profile =
            SchemaProfile::Unspecified
    ) noexcept
        : profile_(profile)
    {
    }

    // Returns the selected schema source profile.
    [[nodiscard]]
    constexpr SchemaProfile profile() const noexcept
    {
        return profile_;
    }

    // Returns the reported field kind and any
    // supported candidate interpretation.
    //
    // The supplied FieldDefinition is never
    // modified by this operation.
    //
    // The original type token remains the source
    // for identifying the reported field kind.
    [[nodiscard]]
    FieldTypeResolution resolve(
        const FieldDefinition& field
    ) const noexcept;

private:

    SchemaProfile profile_ =
        SchemaProfile::Unspecified;
};

} // namespace reclone::rsz::schema
