#include "reclone/rsz/schema/field_type_resolver.hpp"

#include <cstdint>
#include <string_view>

namespace reclone::rsz::schema
{

namespace
{

struct ReportedTypeEntry
{
    std::string_view token;
    FieldKind kind;
};

// REClone metadata identifiers.
//
// These mappings recognize reported tokens only.
// They do not establish binary representations.

constexpr ReportedTypeEntry reported_types[]{
    {"Bool", FieldKind::Boolean},
    {"Boolean", FieldKind::Boolean},

    {"S8", FieldKind::S8},
    {"S16", FieldKind::S16},
    {"S32", FieldKind::S32},
    {"S64", FieldKind::S64},

    {"U8", FieldKind::U8},
    {"U16", FieldKind::U16},
    {"U32", FieldKind::U32},
    {"U64", FieldKind::U64},

    {"F16", FieldKind::F16},
    {"F32", FieldKind::F32},
    {"F64", FieldKind::F64},

    {"String", FieldKind::String},
    {"Guid", FieldKind::Guid},

    {"Object", FieldKind::ObjectReference},
    {"UserData", FieldKind::UserData},
    {"GameObjectRef", FieldKind::GameObjectReference},
    {"Resource", FieldKind::Resource},
    {"Uri", FieldKind::Uri},

    {"Float2", FieldKind::Float2},
    {"Float3", FieldKind::Float3},
    {"Float4", FieldKind::Float4},

    {"Int2", FieldKind::Int2},
    {"Int3", FieldKind::Int3},
    {"Int4", FieldKind::Int4},

    {"Uint2", FieldKind::Uint2},
    {"Uint3", FieldKind::Uint3},

    {"Vec2", FieldKind::Vec2},
    {"Vec3", FieldKind::Vec3},
    {"Vec4", FieldKind::Vec4},

    {"Half4", FieldKind::Half4},
    {"Mat4", FieldKind::Mat4},
    {"Quaternion", FieldKind::Quaternion},

    {"AABB", FieldKind::Aabb},
    {"Aabb", FieldKind::Aabb},

    {"Capsule", FieldKind::Capsule},
    {"Color", FieldKind::Color},
    {"Cylinder", FieldKind::Cylinder},
    {"Frustum", FieldKind::Frustum},
    {"KeyFrame", FieldKind::KeyFrame},

    {"OBB", FieldKind::Obb},
    {"Obb", FieldKind::Obb},

    {"Plane", FieldKind::Plane},
    {"Point", FieldKind::Point},
    {"Position", FieldKind::Position},
    {"Range", FieldKind::Range},
    {"RangeI", FieldKind::RangeI},
    {"Rect", FieldKind::Rect},
    {"RuntimeType", FieldKind::RuntimeType},
    {"Size", FieldKind::Size},
    {"Sphere", FieldKind::Sphere},
    {"Struct", FieldKind::Struct},
    {"Triangle", FieldKind::Triangle},

    {"Data", FieldKind::Data},
    {"DateTime", FieldKind::DateTime},
    {"C8", FieldKind::C8},

       {"Line", FieldKind::Line},
    {"LineSegment", FieldKind::LineSegment},
    {"PlaneXZ", FieldKind::PlaneXZ},
    {"Segment", FieldKind::Segment},

    // Extended metadata type identifiers.
    // Binary representations remain unverified.

    {"Enum", FieldKind::Enum},
    {"Area", FieldKind::Area},
    {"Cone", FieldKind::Cone}
};

// Describes a metadata-based candidate correction.
//
// Every property must match the original audit
// evidence before applying a candidate.

struct CandidateRule
{
    std::string_view token;

    std::string_view original_type;

    std::uint32_t size;

    std::uint32_t alignment;

    bool is_array;

    bool is_native;

    FieldKind candidate_kind;
};


// Candidate interpretations for the pinned
// RE2 legacy RE_RSZ schema.
//
// Source revision:
// 56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e
//
// Evidence:
// docs/research/rsz-re2-legacy-type-audit.md
//
// These rules are NOT verified binary layouts.

constexpr CandidateRule re2_legacy_rules[]{
    {
        "Line",
        "via.LineSegment",
        32, 16, false, false,
        FieldKind::LineSegment
    },
    {
        "LineSegment",
        "via.OBB",
        80, 16, false, false,
        FieldKind::Obb
    },
    {
        "OBB",
        "via.Plane",
        16, 16, false, false,
        FieldKind::Plane
    },
    {
        "PlaneXZ",
        "via.Point",
        8, 4, false, false,
        FieldKind::Point
    },
    {
        "Point",
        "via.Range",
        8, 4, false, false,
        FieldKind::Range
    },
    {
        "Range",
        "via.RangeI",
        8, 4, false, false,
        FieldKind::RangeI
    },
    {
        "Segment",
        "via.Size",
        8, 4, false, false,
        FieldKind::Size
    },
    {
        "Size",
        "via.Sphere",
        16, 16, false, false,
        FieldKind::Sphere
    },
    {
        "Uri",
        "via.GameObjectRef",
        16, 8, false, false,
        FieldKind::GameObjectReference
    },
    {
        "Uri",
        "System.Collections.Generic.List`1<via.GameObjectRef>",
        16, 8, true, false,
        FieldKind::GameObjectReference
    },
    {
        "GameObjectRef",
        "System.Type",
        8, 8, false, false,
        FieldKind::RuntimeType
    }
};


[[nodiscard]]
bool matches_rule(
    const FieldDefinition& field,
    const CandidateRule& rule
) noexcept
{
    return field.type_name == rule.token
        && field.original_type_name == rule.original_type
        && field.size == rule.size
        && field.alignment == rule.alignment
        && field.is_array == rule.is_array
        && field.is_native == rule.is_native;
}


// Apply candidate corrections only for the
// explicitly selected RE2 legacy schema profile.

void apply_re2_legacy_rules(
    const FieldDefinition& field,
    FieldTypeResolution& result
) noexcept
{
    bool affected_token = false;

    for (const auto& rule : re2_legacy_rules)
    {
        if (field.type_name != rule.token)
        {
            continue;
        }

        affected_token = true;

        if (matches_rule(field, rule))
        {
            result.candidate_kind =
                rule.candidate_kind;

            result.status =
                FieldTypeResolutionStatus::
                    CandidateCorrection;

            return;
        }
    }

    // A known affected token without an exact
    // metadata match must not be corrected.

    if (affected_token)
    {
        result.status =
            field.original_type_name.empty()
                ? FieldTypeResolutionStatus::Unresolved
                : FieldTypeResolutionStatus::
                    ConflictingMetadata;
    }
}

} // namespace


FieldKind identify_reported_field_kind(
    std::string_view type_name
) noexcept
{
    for (const auto& entry : reported_types)
    {
        if (entry.token == type_name)
        {
            return entry.kind;
        }
    }

    return FieldKind::Unknown;
}


FieldTypeResolution FieldTypeResolver::resolve(
    const FieldDefinition& field
) const noexcept
{
    FieldTypeResolution result;

    // Always identify the reported kind from the
    // preserved original serialized token.

    result.reported_kind =
        identify_reported_field_kind(
            field.type_name
        );

    // Unknown tokens remain unresolved.

    if (result.reported_kind == FieldKind::Unknown)
    {
        result.status =
            FieldTypeResolutionStatus::Unresolved;

        return result;
    }

    // Generic Data does not provide sufficient
    // evidence for a semantic type interpretation.
    //
    // Never infer its meaning from size alone.

    if (result.reported_kind == FieldKind::Data)
    {
        result.status =
            FieldTypeResolutionStatus::OpaqueData;

        return result;
    }

    result.status =
        FieldTypeResolutionStatus::ReportedOnly;

    switch (profile_)
    {
        case SchemaProfile::Unspecified:
        {
            // No profile-specific corrections.
            break;
        }

        case SchemaProfile::Re2LegacyReRsz56f45a8:
        {
            apply_re2_legacy_rules(
                field,
                result
            );

            break;
        }

        default:
        {
            // Unsupported schema profiles remain
            // unresolved rather than being guessed.

            result.status =
                FieldTypeResolutionStatus::Unresolved;

            break;
        }
    }

    return result;
}

} // namespace reclone::rsz::schema
