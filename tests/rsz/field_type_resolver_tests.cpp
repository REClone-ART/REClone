#include "reclone/rsz/schema/field_type_resolver.hpp"

#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>

using namespace reclone::rsz::schema;

namespace
{

int failures = 0;

void check(
    bool condition,
    const std::string& message
)
{
    if (!condition)
    {
        std::cerr << "[FAIL] "
                  << message << '\n';

        ++failures;
    }
    else
    {
        std::cout << "[PASS] "
                  << message << '\n';
    }
}


FieldDefinition make_field(
    std::string_view token,
    std::string_view original_type,
    std::uint32_t size,
    std::uint32_t alignment,
    bool is_array = false,
    bool is_native = false
)
{
    FieldDefinition field;

    field.name = "TestField";

    field.type_name = token;

    field.original_type_name = original_type;

    field.kind =
        identify_reported_field_kind(token);

    field.size = size;

    field.alignment = alignment;

    field.is_array = is_array;

    field.is_native = is_native;

    return field;
}


void test_schema_profiles()
{
    const FieldTypeResolver default_resolver;

    check(
        default_resolver.profile() ==
            SchemaProfile::Unspecified,
        "Default resolver profile is unspecified"
    );

    check(
        !get_schema_profile_info(
            SchemaProfile::Unspecified
        ).has_value(),
        "Unspecified profile has no provenance"
    );

    constexpr auto profile =
        SchemaProfile::Re2LegacyReRsz56f45a8;

    const FieldTypeResolver resolver(profile);

    check(
        resolver.profile() == profile,
        "Preserve explicitly selected profile"
    );

    const auto info =
        get_schema_profile_info(profile);

    check(
        info.has_value(),
        "RE2 profile provides provenance"
    );

    if (info.has_value())
    {
        check(
            info->name ==
                "re2-legacy-re-rsz-56f45a8",
            "Preserve profile identifier"
        );

        check(
            info->filename == "rszre2.json",
            "Preserve source filename"
        );

        check(
            info->source == "alphazolam/RE_RSZ",
            "Preserve upstream source"
        );

        check(
            info->revision ==
                "56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e",
            "Preserve pinned upstream revision"
        );

        check(
            info->sha256 ==
                "62a7daea53b4a47636e024682c903583ba145b447a2ad96b02c51f1d7a4c96b1",
            "Preserve expected schema checksum"
        );
    }

    check(
        !get_schema_profile_info(
            static_cast<SchemaProfile>(255)
        ).has_value(),
        "Unsupported profile has no provenance"
    );
}


void test_reported_token_recognition()
{
    struct TokenCase
    {
        std::string_view token;
        FieldKind expected;
    };

    constexpr TokenCase cases[]{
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
        {"Enum", FieldKind::Enum},
        {"Area", FieldKind::Area},
        {"Cone", FieldKind::Cone}
    };

    for (const auto& entry : cases)
    {
        check(
            identify_reported_field_kind(
                entry.token
            ) == entry.expected,
            "Recognize token: " +
                std::string(entry.token)
        );
    }

    check(
        identify_reported_field_kind(
            "FutureEngineType"
        ) == FieldKind::Unknown,
        "Preserve unknown future token"
    );

    check(
        identify_reported_field_kind(
            ""
        ) == FieldKind::Unknown,
        "Empty token remains unknown"
    );

    check(
        identify_reported_field_kind(
            "u32"
        ) == FieldKind::Unknown,
        "Token recognition is case-sensitive"
    );
}

void test_reported_only_resolution()
{
    const FieldTypeResolver resolver;

    auto field = make_field(
        "U32",
        "System.UInt32",
        4,
        4
    );

    field.kind = FieldKind::S32;

    const auto result =
        resolver.resolve(field);

    check(
        result.reported_kind ==
            FieldKind::U32,
        "Resolve from original token"
    );

    check(
        result.status ==
            FieldTypeResolutionStatus::ReportedOnly,
        "Recognized token remains reported-only"
    );

    check(
        result.has_recognized_token(),
        "Recognized token predicate"
    );

    check(
        !result.candidate_kind.has_value(),
        "No speculative candidate correction"
    );

    check(
        !result.has_candidate_correction(),
        "No candidate correction predicate"
    );

    check(
        !result.requires_type_research(),
        "Reported-only semantic research predicate"
    );

    check(
        field.kind == FieldKind::S32,
        "Resolver does not modify cached field kind"
    );

    // Extended field type regression tests.
    // These fixtures are synthetic and do not
    // represent verified binary layouts.

    const FieldTypeResolver legacy_resolver(
        SchemaProfile::Re2LegacyReRsz56f45a8
    );

    struct ExtendedTypeCase
    {
        std::string_view token;
        FieldKind expected;
    };

    constexpr ExtendedTypeCase cases[]{
        {"Enum", FieldKind::Enum},
        {"Area", FieldKind::Area},
        {"Cone", FieldKind::Cone}
    };

    for (const auto& entry : cases)
    {
        const auto extended_field = make_field(
            entry.token,
            "Synthetic.TestType",
            16,
            8,
            true,
            true
        );

        const auto original = extended_field;

        const auto generic =
            resolver.resolve(extended_field);

        const auto legacy =
            legacy_resolver.resolve(extended_field);

        const std::string label(entry.token);

        check(
            generic.reported_kind == entry.expected &&
            legacy.reported_kind == entry.expected,
            label + ": preserve reported field kind"
        );

        check(
            generic.has_recognized_token() &&
            legacy.has_recognized_token(),
            label + ": recognize serialized token"
        );

        check(
            generic.status ==
                FieldTypeResolutionStatus::ReportedOnly &&
            legacy.status ==
                FieldTypeResolutionStatus::ReportedOnly,
            label + ": preserve reported-only status"
        );

        check(
            !generic.candidate_kind.has_value() &&
            !legacy.candidate_kind.has_value(),
            label + ": no speculative correction"
        );

        check(
            extended_field.name == original.name &&
            extended_field.kind == original.kind &&
            extended_field.type_name ==
                original.type_name &&
            extended_field.original_type_name ==
                original.original_type_name &&
            extended_field.size == original.size &&
            extended_field.alignment ==
                original.alignment &&
            extended_field.is_array ==
                original.is_array &&
            extended_field.is_native ==
                original.is_native,
            label + ": preserve original metadata"
        );
    }

    check(
        identify_reported_field_kind("enum") ==
            FieldKind::Unknown &&
        identify_reported_field_kind("area") ==
            FieldKind::Unknown &&
        identify_reported_field_kind("cone") ==
            FieldKind::Unknown,
        "Extended token recognition is case-sensitive"
    );

    check(
        FieldKind::Enum != FieldKind::S32 &&
        FieldKind::Enum != FieldKind::U32,
        "Enum remains an independent metadata kind"
    );
}



void test_re2_candidate_corrections()
{
    const FieldTypeResolver resolver(
        SchemaProfile::Re2LegacyReRsz56f45a8
    );

    struct CandidateCase
    {
        std::string_view token;

        std::string_view original_type;

        std::uint32_t size;

        std::uint32_t alignment;

        bool is_array;

        bool is_native;

        FieldKind reported;

        FieldKind candidate;
    };

    constexpr CandidateCase cases[]{
        {
            "Line",
            "via.LineSegment",
            32, 16, false, false,
            FieldKind::Line,
            FieldKind::LineSegment
        },
        {
            "LineSegment",
            "via.OBB",
            80, 16, false, false,
            FieldKind::LineSegment,
            FieldKind::Obb
        },
        {
            "OBB",
            "via.Plane",
            16, 16, false, false,
            FieldKind::Obb,
            FieldKind::Plane
        },
        {
            "PlaneXZ",
            "via.Point",
            8, 4, false, false,
            FieldKind::PlaneXZ,
            FieldKind::Point
        },
        {
            "Point",
            "via.Range",
            8, 4, false, false,
            FieldKind::Point,
            FieldKind::Range
        },
        {
            "Range",
            "via.RangeI",
            8, 4, false, false,
            FieldKind::Range,
            FieldKind::RangeI
        },
        {
            "Segment",
            "via.Size",
            8, 4, false, false,
            FieldKind::Segment,
            FieldKind::Size
        },
        {
            "Size",
            "via.Sphere",
            16, 16, false, false,
            FieldKind::Size,
            FieldKind::Sphere
        },
        {
            "Uri",
            "via.GameObjectRef",
            16, 8, false, false,
            FieldKind::Uri,
            FieldKind::GameObjectReference
        },
        {
            "Uri",
            "System.Collections.Generic.List`1<via.GameObjectRef>",
            16, 8, true, false,
            FieldKind::Uri,
            FieldKind::GameObjectReference
        },
        {
            "GameObjectRef",
            "System.Type",
            8, 8, false, false,
            FieldKind::GameObjectReference,
            FieldKind::RuntimeType
        }
    };

    for (const auto& entry : cases)
    {
        const auto field = make_field(
            entry.token,
            entry.original_type,
            entry.size,
            entry.alignment,
            entry.is_array,
            entry.is_native
        );

        const auto result =
            resolver.resolve(field);

        const std::string label =
            std::string(entry.token) +
            " -> " +
            std::string(entry.original_type);

        check(
            result.reported_kind ==
                entry.reported,
            label + ": preserve reported kind"
        );

        check(
            result.status ==
                FieldTypeResolutionStatus::
                    CandidateCorrection,
            label + ": candidate status"
        );

        check(
            result.candidate_kind.has_value()
                && *result.candidate_kind ==
                    entry.candidate,
            label + ": expected candidate kind"
        );

        check(
            result.has_candidate_correction(),
            label + ": candidate predicate"
        );

        check(
            result.requires_type_research(),
            label + ": further research required"
        );
    }
}


void test_profile_isolation()
{
    const auto field = make_field(
        "LineSegment",
        "via.OBB",
        80,
        16
    );

    const FieldTypeResolver generic_resolver;

    const FieldTypeResolver legacy_resolver(
        SchemaProfile::Re2LegacyReRsz56f45a8
    );

    const auto generic =
        generic_resolver.resolve(field);

    const auto legacy =
        legacy_resolver.resolve(field);

    check(
        generic.status ==
            FieldTypeResolutionStatus::
                ReportedOnly,
        "Unspecified profile applies no correction"
    );

    check(
        !generic.candidate_kind.has_value(),
        "Candidate does not leak between profiles"
    );

    check(
        legacy.has_candidate_correction(),
        "Explicit legacy profile permits candidate"
    );

    const FieldTypeResolver unsupported(
        static_cast<SchemaProfile>(255)
    );

    const auto result =
        unsupported.resolve(field);

    check(
        result.status ==
            FieldTypeResolutionStatus::Unresolved,
        "Unsupported profile remains unresolved"
    );

    check(
        !result.candidate_kind.has_value(),
        "Unsupported profile cannot correct types"
    );
}


void test_conflicting_metadata()
{
    const FieldTypeResolver resolver(
        SchemaProfile::Re2LegacyReRsz56f45a8
    );

    const auto valid = make_field(
        "LineSegment",
        "via.OBB",
        80,
        16
    );

    const auto expect_conflict =
        [&resolver](
            const FieldDefinition& field,
            const std::string& label
        )
    {
        const auto result =
            resolver.resolve(field);

        check(
            result.status ==
                FieldTypeResolutionStatus::
                    ConflictingMetadata,
            label
        );

        check(
            !result.candidate_kind.has_value(),
            label + ": no candidate correction"
        );
    };

    auto field = valid;

    field.size = 32;

    expect_conflict(
        field,
        "Reject mismatched field size"
    );

    field = valid;

    field.alignment = 8;

    expect_conflict(
        field,
        "Reject mismatched alignment"
    );

    field = valid;

    field.original_type_name = "via.LineSegment";

    expect_conflict(
        field,
        "Reject mismatched original engine type"
    );

    field = valid;

    field.is_array = true;

    expect_conflict(
        field,
        "Reject mismatched array flag"
    );

    field = valid;

    field.is_native = true;

    expect_conflict(
        field,
        "Reject mismatched native flag"
    );

    field = valid;

    field.original_type_name.clear();

    const auto missing =
        resolver.resolve(field);

    check(
        missing.status ==
            FieldTypeResolutionStatus::Unresolved,
        "Missing original type remains unresolved"
    );

    check(
        !missing.candidate_kind.has_value(),
        "Do not infer missing original type"
    );
}


void test_opaque_data()
{
    const FieldTypeResolver generic_resolver;

    const FieldTypeResolver legacy_resolver(
        SchemaProfile::Re2LegacyReRsz56f45a8
    );

    constexpr std::uint32_t sizes[]{
        1, 2, 4, 8, 16, 32, 64
    };

    for (const auto size : sizes)
    {
        const auto field = make_field(
            "Data",
            "",
            size,
            1
        );

        const auto generic =
            generic_resolver.resolve(field);

        const auto legacy =
            legacy_resolver.resolve(field);

        check(
            generic.is_opaque() &&
            legacy.is_opaque(),
            "Preserve opaque Data of size " +
                std::to_string(size)
        );

        check(
            legacy.reported_kind ==
                FieldKind::Data,
            "Preserve reported Data kind"
        );

        check(
            !generic.candidate_kind.has_value() &&
            !legacy.candidate_kind.has_value(),
            "Do not infer Data type from size"
        );

        check(
            legacy.requires_type_research(),
            "Opaque Data requires further research"
        );
    }

    const auto typed_data = make_field(
        "Data",
        "System.UInt32",
        4,
        4
    );

    check(
        legacy_resolver.resolve(
            typed_data
        ).is_opaque(),
        "Do not infer generic Data from a type name"
    );
}


void test_unknown_fields()
{
    const FieldTypeResolver resolver(
        SchemaProfile::Re2LegacyReRsz56f45a8
    );

    const auto field = make_field(
        "FutureEngineType",
        "via.FutureType",
        16,
        8,
        true,
        true
    );

    const auto result =
        resolver.resolve(field);

    check(
        result.reported_kind ==
            FieldKind::Unknown,
        "Unknown field preserves unknown kind"
    );

    check(
        result.status ==
            FieldTypeResolutionStatus::Unresolved,
        "Unknown field remains unresolved"
    );

    check(
        !result.has_recognized_token(),
        "Unknown token recognition predicate"
    );

    check(
        !result.candidate_kind.has_value(),
        "Unknown field receives no guessed candidate"
    );

    check(
        result.requires_type_research(),
        "Unknown field requires further research"
    );
}


void test_metadata_preservation()
{
    const FieldTypeResolver resolver(
        SchemaProfile::Re2LegacyReRsz56f45a8
    );

    const auto field = make_field(
        "Uri",
        "System.Collections.Generic.List`1<via.GameObjectRef>",
        16,
        8,
        true,
        false
    );

    const auto original = field;

    const auto result =
        resolver.resolve(field);

    check(
        result.has_candidate_correction(),
        "Metadata preservation fixture resolves"
    );

    check(
        field.name == original.name &&
        field.kind == original.kind &&
        field.type_name == original.type_name &&
        field.original_type_name ==
            original.original_type_name &&
        field.size == original.size &&
        field.alignment == original.alignment &&
        field.is_array == original.is_array &&
        field.is_native == original.is_native,
        "Resolution preserves all original metadata"
    );
}

} // namespace


int main()
{
    std::cout
        << "REClone Field Type Resolver Tests\n\n";

    try
    {
        test_schema_profiles();

        test_reported_token_recognition();

        test_reported_only_resolution();

        test_re2_candidate_corrections();

        test_profile_isolation();

        test_conflicting_metadata();

        test_opaque_data();

        test_unknown_fields();

        test_metadata_preservation();
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "[FAIL] Unexpected exception: "
            << error.what() << '\n';

        return 1;
    }

    std::cout << '\n';

    if (failures != 0)
    {
        std::cerr
            << failures
            << " test(s) failed.\n";

        return 1;
    }

    std::cout
        << "All field type resolver tests passed.\n";

    return 0;
}
