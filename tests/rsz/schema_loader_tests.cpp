
#include "reclone/rsz/schema/schema_loader.hpp"

#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>

using namespace reclone::rsz::schema;

namespace
{

int failures = 0;

void check(bool condition, const std::string& message)
{
    if (!condition)
    {
        std::cerr << "[FAIL] " << message << '\n';
        ++failures;
    }
    else
    {
        std::cout << "[PASS] " << message << '\n';
    }
}

// Synthetic schema following the original
// RE Engine RSZ JSON metadata structure.

constexpr std::string_view valid_schema = R"json(
{
    "12345678": {
        "name": "via.TestObject",
        "crc": "abcdef01",
        "native": true,
        "fields": [
            {
                "name": "Zeta",
                "type": "U32",
                "original_type": "System.UInt32",
                "align": 4,
                "size": 4,
                "array": false,
                "native": true
            },
            {
                "name": "Alpha",
                "type": "String",
                "original_type": "System.String",
                "align": 4,
                "size": 4,
                "array": true,
                "native": false
            }
        ]
    },
    "0x87654321": {
        "name": "via.SecondObject",
        "crc": 4294967295,
        "fields": []
    }
}
)json";

constexpr std::string_view unknown_schema = R"json(
{
    "1000": {
        "name": "via.UnknownFieldObject",
        "crc": "1234",
        "fields": [
            {
                "name": "UnknownField",
                "type": "FutureEngineType",
                "original_type": "via.FutureType",
                "align": 8,
                "size": 16,
                "array": false,
                "native": false
            }
        ]
    }
}
)json";

void expect_failure(
    std::string_view input,
    SchemaLoadStatus expected,
    const std::string& message
)
{
    const SchemaLoader loader;

    const auto result = loader.load(input);

    check(
        result.status == expected &&
        !result.succeeded() &&
        !result.registry.has_value() &&
        !result.error_message.empty(),
        message
    );
}

void test_valid_schema()
{
    const SchemaLoader loader;
    const auto result = loader.load(valid_schema);

    check(result.succeeded(), "Load valid RSZ schema");

    if (!result.succeeded())
    {
        std::cerr << result.error_message << '\n';
        return;
    }

    const auto& registry = *result.registry;

    check(registry.size() == 2, "Registry class count");

    check(
        result.statistics.class_count == 2,
        "Statistics class count"
    );

    check(
        result.statistics.field_count == 2,
        "Statistics field count"
    );

    check(
        result.statistics.unknown_field_count == 0,
        "No unknown field types"
    );

    const auto* definition =
        registry.find_by_id(0x12345678u);

    check(
        definition != nullptr,
        "Find class by hexadecimal type ID"
    );

    check(
        registry.find_by_name("via.TestObject") != nullptr,
        "Find imported class by name"
    );

    if (definition != nullptr)
    {
        check(
            definition->name == "via.TestObject",
            "Preserve original class name"
        );

        check(
            definition->crc == 0xABCDEF01u,
            "Convert hexadecimal CRC"
        );

        check(
            definition->is_native,
            "Preserve native class flag"
        );

        check(
            definition->fields.size() == 2,
            "Preserve class fields"
        );

        if (definition->fields.size() == 2)
        {
            const auto& first = definition->fields[0];
            const auto& second = definition->fields[1];

            check(
                first.name == "Zeta" &&
                second.name == "Alpha",
                "Preserve original field ordering"
            );

            check(
                first.kind == FieldKind::U32,
                "Map U32 field type"
            );

            check(
                second.kind == FieldKind::String,
                "Map String field type"
            );

            check(
                first.type_name == "U32",
                "Preserve serialized type token"
            );

            check(
                first.original_type_name == "System.UInt32",
                "Preserve original engine type"
            );

            check(
                first.alignment == 4,
                "Preserve field alignment"
            );

            check(
                first.size == 4,
                "Preserve field size"
            );

            check(
                first.is_native && !second.is_native,
                "Preserve native field flags"
            );

            check(
                !first.is_array && second.is_array,
                "Preserve array flags"
            );
        }
    }

    const auto* second_class =
        registry.find_by_id(0x87654321u);

    check(
        second_class != nullptr,
        "Accept hexadecimal prefix in type ID"
    );

    check(
        second_class != nullptr &&
        second_class->crc == 0xFFFFFFFFu,
        "Accept maximum unsigned numeric CRC"
    );

    check(
        registry.crc_matches(
            0x12345678u,
            0xABCDEF01u
        ),
        "Validate imported class CRC"
    );
}

void test_unknown_field_types()
{
    const SchemaLoader loader;

    const auto result =
        loader.load(unknown_schema);

    check(
        result.succeeded(),
        "Accept unknown field type in default mode"
    );

    if (result.succeeded())
    {
        const auto& statistics = result.statistics;

        check(
            statistics.unknown_field_count == 1,
            "Count unknown field types"
        );

        check(
            statistics.field_count == 1,
            "Count total serialized fields"
        );

        check(
            statistics.unknown_fields.size() == 1,
            "Collect unknown field diagnostics"
        );

        const auto* definition =
            result.registry->find_by_id(0x1000u);

        check(
            definition != nullptr &&
            definition->fields.size() == 1,
            "Preserve unknown field definition"
        );

        if (
            definition != nullptr &&
            definition->fields.size() == 1
        )
        {
            const auto& field = definition->fields[0];

            check(
                field.kind == FieldKind::Unknown,
                "Assign unknown field kind"
            );

            check(
                field.type_name == "FutureEngineType",
                "Preserve unknown original token"
            );

            check(
                field.original_type_name == "via.FutureType",
                "Preserve unknown engine type name"
            );
        }

        if (statistics.unknown_fields.size() == 1)
        {
            const auto& diagnostic =
                statistics.unknown_fields[0];

            check(
                diagnostic.class_type_id == 0x1000u,
                "Preserve diagnostic class type ID"
            );

            check(
                diagnostic.class_name ==
                    "via.UnknownFieldObject",
                "Preserve diagnostic class name"
            );

            check(
                diagnostic.field_index == 0,
                "Preserve diagnostic field index"
            );

            check(
                diagnostic.field_name == "UnknownField",
                "Preserve diagnostic field name"
            );

            check(
                diagnostic.type_name == "FutureEngineType",
                "Preserve diagnostic serialized type"
            );

            check(
                diagnostic.original_type_name ==
                    "via.FutureType",
                "Preserve diagnostic original type"
            );

            check(
                diagnostic.size == 16,
                "Preserve diagnostic field size"
            );

            check(
                diagnostic.alignment == 8,
                "Preserve diagnostic field alignment"
            );

            check(
                !diagnostic.is_array,
                "Preserve diagnostic array flag"
            );

            check(
                !diagnostic.is_native,
                "Preserve diagnostic native flag"
            );
        }
    }

    // Test multiple unknown fields, mixed known
    // and unknown types, and unnamed classes.

    constexpr std::string_view mixed_schema = R"json(
    {
        "2000": {
            "name": "via.MixedObject",
            "crc": "1234",
            "fields": [
                {
                    "name": "KnownValue",
                    "type": "U32",
                    "align": 4,
                    "size": 4
                },
                {
                    "name": "UnknownArray",
                    "type": "FutureArrayType",
                    "original_type": "via.FutureArray",
                    "align": 16,
                    "size": 32,
                    "array": true,
                    "native": true
                }
            ]
        },
        "3000": {
            "name": "",
            "crc": "5678",
            "fields": [
                {
                    "name": "UnknownValue",
                    "type": "FutureValueType",
                    "align": 8,
                    "size": 8
                }
            ]
        }
    }
    )json";

    const auto mixed_result =
        loader.load(mixed_schema);

    check(
        mixed_result.succeeded(),
        "Load mixed known and unknown fields"
    );

    if (mixed_result.succeeded())
    {
        const auto& statistics =
            mixed_result.statistics;

        check(
            statistics.class_count == 2,
            "Count mixed schema classes"
        );

        check(
            statistics.field_count == 3,
            "Count mixed schema fields"
        );

        check(
            statistics.unknown_field_count == 2,
            "Count multiple unknown fields"
        );

        check(
            statistics.unknown_fields.size() == 2,
            "Collect all unknown field diagnostics"
        );

        if (statistics.unknown_fields.size() == 2)
        {
            const auto& first =
                statistics.unknown_fields[0];

            const auto& second =
                statistics.unknown_fields[1];

            check(
                first.class_type_id == 0x2000u &&
                first.field_index == 1,
                "Preserve original field position"
            );

            check(
                first.is_array && first.is_native,
                "Preserve enabled serialization flags"
            );

            check(
                first.size == 32 &&
                first.alignment == 16,
                "Preserve unknown array metadata"
            );

            check(
                second.class_type_id == 0x3000u &&
                second.class_name.empty(),
                "Preserve diagnostics for unnamed classes"
            );

            check(
                second.field_index == 0,
                "Reset field index for each class"
            );

            check(
                second.original_type_name.empty(),
                "Preserve absent original type name"
            );

            check(
                !second.is_array && !second.is_native,
                "Preserve default serialization flags"
            );
        }
    }

    // Strict mode must continue rejecting
    // unrecognized serialized field types.

    SchemaLoadOptions options;
    options.reject_unknown_field_types = true;

    const auto strict_result =
        loader.load(unknown_schema, options);

    check(
        strict_result.status ==
            SchemaLoadStatus::InvalidSchema &&
        !strict_result.succeeded() &&
        !strict_result.registry.has_value(),
        "Reject unknown field type in strict mode"
    );

    check(
        strict_result.error_message.find(
            "FutureEngineType"
        ) != std::string::npos,
        "Report unsupported type in strict mode"
    );

    const auto strict_mixed_result =
        loader.load(mixed_schema, options);

    check(
        strict_mixed_result.status ==
            SchemaLoadStatus::InvalidSchema &&
        !strict_mixed_result.registry.has_value(),
        "Reject mixed unknown fields in strict mode"
    );

    const auto known_result =
        loader.load(valid_schema, options);

    check(
        known_result.succeeded(),
        "Accept recognized field types in strict mode"
    );

    if (known_result.succeeded())
    {
        check(
            known_result.statistics.unknown_field_count == 0,
            "Report zero unknown fields for known schema"
        );

        check(
            known_result.statistics.unknown_fields.empty(),
            "Do not retain diagnostics between schema loads"
        );
    }
}

void test_extended_field_types()
{
    // Synthetic metadata fixture.
    // Sizes and alignments are not verified
    // binary layout definitions.

    constexpr std::string_view extended_schema = R"json(
    {
        "4000": {
            "name": "Synthetic.ExtendedTypes",
            "crc": "1234",
            "fields": [
                {
                    "name": "EnumValue",
                    "type": "Enum",
                    "original_type": "Synthetic.EnumType",
                    "align": 4,
                    "size": 4,
                    "array": false,
                    "native": false
                },
                {
                    "name": "AreaValue",
                    "type": "Area",
                    "original_type": "Synthetic.AreaType",
                    "align": 8,
                    "size": 32,
                    "array": true,
                    "native": false
                },
                {
                    "name": "ConeValue",
                    "type": "Cone",
                    "original_type": "Synthetic.ConeType",
                    "align": 16,
                    "size": 48,
                    "array": false,
                    "native": true
                }
            ]
        }
    }
    )json";

    const SchemaLoader loader;

    constexpr SchemaProfile profiles[]{
        SchemaProfile::Unspecified,
        SchemaProfile::Re2LegacyReRsz56f45a8
    };

    for (const auto profile : profiles)
    {
        SchemaLoadOptions options;

        options.profile = profile;

        options.reject_unknown_field_types = true;

        const auto result =
            loader.load(extended_schema, options);

        check(
            result.succeeded(),
            "Accept extended field types in strict mode"
        );

        if (!result.succeeded())
        {
            std::cerr << result.error_message << '\n';
            continue;
        }

        check(
            result.profile == profile,
            "Preserve selected schema profile"
        );

        const auto& statistics = result.statistics;

        check(
            statistics.class_count == 1,
            "Count extended schema classes"
        );

        check(
            statistics.field_count == 3,
            "Count extended schema fields"
        );

        check(
            statistics.unknown_field_count == 0 &&
            statistics.unknown_fields.empty(),
            "All extended tokens are recognized"
        );

        const auto& resolution = statistics.resolution;

        check(
            resolution.reported_only_count == 3,
            "Extended fields remain reported-only"
        );

        check(
            resolution.candidate_correction_count == 0 &&
            resolution.conflicting_metadata_count == 0 &&
            resolution.opaque_data_count == 0 &&
            resolution.unresolved_count == 0,
            "No speculative field interpretation"
        );

        check(
            resolution.total_count() == 3 &&
            statistics.resolution_diagnostics.empty(),
            "Preserve resolution statistics"
        );

        const auto* definition =
            result.registry->find_by_id(0x4000u);

        check(
            definition != nullptr &&
            definition->fields.size() == 3,
            "Preserve all extended field definitions"
        );

        if (
            definition == nullptr ||
            definition->fields.size() != 3
        )
        {
            continue;
        }

        const auto& enum_field =
            definition->fields[0];

        const auto& area_field =
            definition->fields[1];

        const auto& cone_field =
            definition->fields[2];

        check(
            enum_field.kind == FieldKind::Enum &&
            enum_field.type_name == "Enum" &&
            enum_field.name == "EnumValue" &&
            enum_field.original_type_name ==
                "Synthetic.EnumType" &&
            enum_field.size == 4 &&
            enum_field.alignment == 4 &&
            !enum_field.is_array &&
            !enum_field.is_native,
            "Preserve Enum field metadata"
        );

        check(
            area_field.kind == FieldKind::Area &&
            area_field.type_name == "Area" &&
            area_field.name == "AreaValue" &&
            area_field.original_type_name ==
                "Synthetic.AreaType" &&
            area_field.size == 32 &&
            area_field.alignment == 8 &&
            area_field.is_array &&
            !area_field.is_native,
            "Preserve Area field metadata"
        );

        check(
            cone_field.kind == FieldKind::Cone &&
            cone_field.type_name == "Cone" &&
            cone_field.name == "ConeValue" &&
            cone_field.original_type_name ==
                "Synthetic.ConeType" &&
            cone_field.size == 48 &&
            cone_field.alignment == 16 &&
            !cone_field.is_array &&
            cone_field.is_native,
            "Preserve Cone field metadata"
        );

        const auto unknown_result =
            loader.load(unknown_schema, options);

        check(
            unknown_result.status ==
                SchemaLoadStatus::InvalidSchema &&
            !unknown_result.succeeded() &&
            !unknown_result.registry.has_value(),
            "Strict mode still rejects unknown tokens"
        );
    }
}



void test_invalid_json()
{
    expect_failure(
        "",
        SchemaLoadStatus::InvalidInput,
        "Reject empty input"
    );

    expect_failure(
        "{",
        SchemaLoadStatus::InvalidJson,
        "Reject malformed JSON"
    );

    expect_failure(
        "[]",
        SchemaLoadStatus::InvalidSchema,
        "Reject array as schema root"
    );

    expect_failure(
        "null",
        SchemaLoadStatus::InvalidSchema,
        "Reject null schema root"
    );
}

void test_invalid_identifiers()
{
    expect_failure(
        R"json({
            "invalid": {
                "name": "via.Test",
                "crc": "1",
                "fields": []
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject invalid hexadecimal type ID"
    );

    expect_failure(
        R"json({
            "100000000": {
                "name": "via.Test",
                "crc": "1",
                "fields": []
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject type ID exceeding 32 bits"
    );

    expect_failure(
        R"json({
            "1": {
                "name": "via.Test",
                "crc": -1,
                "fields": []
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject negative CRC"
    );

    expect_failure(
        R"json({
            "1": {
                "name": "via.Test",
                "crc": 4294967296,
                "fields": []
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject CRC exceeding 32 bits"
    );
}

void test_duplicate_definitions()
{
    expect_failure(
        R"json({
            "1": {
                "name": "via.First",
                "crc": "1",
                "fields": []
            },
            "1": {
                "name": "via.Second",
                "crc": "2",
                "fields": []
            }
        })json",
        SchemaLoadStatus::DuplicateTypeId,
        "Reject duplicate JSON type key"
    );

    expect_failure(
        R"json({
            "2a": {
                "name": "via.First",
                "crc": "1",
                "fields": []
            },
            "0x0000002A": {
                "name": "via.Second",
                "crc": "2",
                "fields": []
            }
        })json",
        SchemaLoadStatus::DuplicateTypeId,
        "Reject equivalent hexadecimal type IDs"
    );

    expect_failure(
        R"json({
            "1": {
                "name": "via.Duplicate",
                "crc": "1",
                "fields": []
            },
            "2": {
                "name": "via.Duplicate",
                "crc": "2",
                "fields": []
            }
        })json",
        SchemaLoadStatus::DuplicateClassName,
        "Reject duplicate class names"
    );

    expect_failure(
        R"json({
            "1": {
                "name": "via.First",
                "name": "via.Second",
                "crc": "1",
                "fields": []
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject duplicate nested JSON keys"
    );
}

void test_invalid_fields()
{
    expect_failure(
        R"json({
            "1": {
                "name": "via.Test",
                "crc": "1",
                "fields": [
                    {
                        "name": "Value",
                        "type": "U32",
                        "align": -4,
                        "size": 4
                    }
                ]
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject negative alignment"
    );

    expect_failure(
        R"json({
            "1": {
                "name": "via.Test",
                "crc": "1",
                "fields": [
                    {
                        "name": "Value",
                        "type": "U32",
                        "align": 4,
                        "size": -1
                    }
                ]
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject negative field size"
    );

    expect_failure(
        R"json({
            "1": {
                "name": "via.Test",
                "crc": "1",
                "fields": {}
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject invalid field array"
    );

expect_failure(
    R"json({
        "1": {
            "crc": "1",
            "fields": []
        }
    })json",
    SchemaLoadStatus::InvalidSchema,
    "Reject missing class name property"
);

// Regression test for unnamed RE2 schema classes.

const SchemaLoader loader;

const auto unnamed_result = loader.load(
    R"json({
        "ffe29e39": {
            "name": "",
            "crc": "37e3fcb",
            "fields": []
        },
        "ffe29e40": {
            "name": "",
            "crc": "1234",
            "fields": []
        }
    })json"
);

check(
    unnamed_result.succeeded(),
    "Accept explicitly unnamed classes"
);

if (unnamed_result.succeeded())
{
    const auto& registry = *unnamed_result.registry;

    check(
        registry.size() == 2,
        "Preserve multiple unnamed classes"
    );

    const auto* definition =
        registry.find_by_id(0xFFE29E39u);

    check(
        definition != nullptr &&
        definition->name.empty(),
        "Preserve original empty class name"
    );

    check(
        registry.crc_matches(
            0xFFE29E39u,
            0x037E3FCBu
        ),
        "Preserve unnamed class CRC"
    );

    check(
        registry.find_by_name("") == nullptr,
        "Exclude unnamed classes from name lookup"
    );

    check(
        !registry.contains(""),
        "Do not register an empty class name"
    );

    check(
        registry.contains(0xFFE29E40u),
        "Preserve second unnamed class identifier"
    );
}


    expect_failure(
        R"json({
            "1": {
                "name": "via.Test",
                "crc": "1"
            }
        })json",
        SchemaLoadStatus::InvalidSchema,
        "Reject missing field array"
    );
}

// Synthetic schema containing all five
// field resolution status categories.

constexpr std::string_view profile_resolution_schema =
R"json(
{
    "1000": {
        "name": "via.ProfileTest",
        "crc": "1234",
        "fields": [
            {
                "name": "KnownValue",
                "type": "U32",
                "original_type": "System.UInt32",
                "size": 4,
                "align": 4,
                "array": false,
                "native": false
            },
            {
                "name": "BoundingBox",
                "type": "LineSegment",
                "original_type": "via.OBB",
                "size": 80,
                "align": 16,
                "array": false,
                "native": false
            },
            {
                "name": "ConflictingBox",
                "type": "LineSegment",
                "original_type": "via.OBB",
                "size": 32,
                "align": 16,
                "array": false,
                "native": false
            },
            {
                "name": "OpaqueValue",
                "type": "Data",
                "original_type": "",
                "size": 4,
                "align": 4,
                "array": false,
                "native": false
            },
            {
                "name": "MissingOriginalType",
                "type": "Point",
                "original_type": "",
                "size": 8,
                "align": 4,
                "array": true,
                "native": false
            },
            {
                "name": "FutureValue",
                "type": "FutureEngineType",
                "original_type": "via.FutureType",
                "size": 16,
                "align": 8,
                "array": false,
                "native": false
            }
        ]
    },
    "2000": {
        "name": "",
        "crc": "5678",
        "fields": [
            {
                "name": "LineValue",
                "type": "Line",
                "original_type": "via.LineSegment",
                "size": 32,
                "align": 16,
                "array": false,
                "native": false
            }
        ]
    }
}
)json";


void test_profile_aware_resolution()
{
    const SchemaLoader loader;

    SchemaLoadOptions options;

    options.profile =
        SchemaProfile::Re2LegacyReRsz56f45a8;

    const auto result =
        loader.load(
            profile_resolution_schema,
            options
        );

    check(
        result.succeeded(),
        "Load schema with explicit RE2 profile"
    );

    if (!result.succeeded())
    {
        std::cerr
            << result.error_message << '\n';

        return;
    }

    check(
        result.profile == options.profile,
        "Preserve selected schema profile"
    );

    const auto& statistics =
        result.statistics;

    const auto& counts =
        statistics.resolution;

    check(
        statistics.class_count == 2,
        "Profile-aware class count"
    );

    check(
        statistics.field_count == 7,
        "Profile-aware field count"
    );

    check(
        statistics.unknown_field_count == 1,
        "Count genuinely unknown tokens"
    );

    check(
        counts.reported_only_count == 1,
        "Count reported-only fields"
    );

    check(
        counts.candidate_correction_count == 2,
        "Count candidate corrections"
    );

    check(
        counts.conflicting_metadata_count == 1,
        "Count conflicting metadata"
    );

    check(
        counts.opaque_data_count == 1,
        "Count opaque Data fields"
    );

    check(
        counts.unresolved_count == 2,
        "Count unresolved fields"
    );

    check(
        counts.total_count() ==
            statistics.field_count,
        "Every field belongs to one category"
    );

    check(
        counts.requires_type_research_count() == 6,
        "Count fields requiring semantic research"
    );

    check(
        statistics.resolution_diagnostics.size() == 5,
        "Collect indexed resolution diagnostics"
    );

    const auto& registry =
        *result.registry;

    const auto* definition =
        registry.find_by_id(0x1000u);

    check(
        definition != nullptr,
        "Find profile-aware class metadata"
    );

    if (
        definition != nullptr &&
        definition->fields.size() == 6
    )
    {
        const auto& field =
            definition->fields[1];

        check(
            field.kind ==
                FieldKind::LineSegment,
            "Preserve reported field kind"
        );

        check(
            field.type_name == "LineSegment",
            "Preserve original serialized token"
        );

        check(
            field.original_type_name == "via.OBB",
            "Preserve original engine type"
        );

        check(
            field.size == 80 &&
            field.alignment == 16,
            "Preserve original size and alignment"
        );

        check(
            !field.is_array &&
            !field.is_native,
            "Preserve original serialization flags"
        );

        check(
            definition->fields[3].kind ==
                FieldKind::Data,
            "Preserve generic Data kind"
        );

        check(
            definition->fields[5].kind ==
                FieldKind::Unknown,
            "Preserve unsupported field kind"
        );
    }
    else
    {
        check(
            false,
            "Preserve complete class field array"
        );
    }

    const auto* unnamed =
        registry.find_by_id(0x2000u);

    check(
        unnamed != nullptr &&
        unnamed->name.empty(),
        "Resolve fields in unnamed classes"
    );

    bool found_candidate = false;
    bool found_conflict = false;
    bool found_missing_type = false;
    bool found_unknown = false;
    bool found_unnamed = false;

    for (
        const auto& diagnostic :
        statistics.resolution_diagnostics
    )
    {
        const auto* owner =
            registry.find_by_id(
                diagnostic.class_type_id
            );

        check(
            owner != nullptr &&
            diagnostic.field_index <
                owner->fields.size(),
            "Resolution diagnostic references valid field"
        );

        if (diagnostic.class_type_id == 0x1000u)
        {
            switch (diagnostic.field_index)
            {
                case 1:
                {
                    found_candidate =
                        diagnostic.resolution.status ==
                            FieldTypeResolutionStatus::
                                CandidateCorrection &&
                        diagnostic.resolution.candidate_kind ==
                            FieldKind::Obb;

                    break;
                }

                case 2:
                {
                    found_conflict =
                        diagnostic.resolution.status ==
                            FieldTypeResolutionStatus::
                                ConflictingMetadata &&
                        !diagnostic.resolution
                            .candidate_kind.has_value();

                    break;
                }

                case 4:
                {
                    found_missing_type =
                        diagnostic.resolution.status ==
                            FieldTypeResolutionStatus::
                                Unresolved &&
                        diagnostic.resolution
                            .has_recognized_token();

                    break;
                }

                case 5:
                {
                    found_unknown =
                        diagnostic.resolution.status ==
                            FieldTypeResolutionStatus::
                                Unresolved &&
                        !diagnostic.resolution
                            .has_recognized_token();

                    break;
                }

                default:
                {
                    check(
                        false,
                        "Unexpected resolution diagnostic"
                    );

                    break;
                }
            }
        }
        else if (
            diagnostic.class_type_id == 0x2000u &&
            diagnostic.field_index == 0
        )
        {
            found_unnamed =
                diagnostic.resolution.status ==
                    FieldTypeResolutionStatus::
                        CandidateCorrection &&
                diagnostic.resolution.candidate_kind ==
                    FieldKind::LineSegment;
        }
        else
        {
            check(
                false,
                "Unexpected diagnostic owner or index"
            );
        }
    }

    check(
        found_candidate,
        "Preserve indexed candidate correction"
    );

    check(
        found_conflict,
        "Preserve conflicting metadata diagnostic"
    );

    check(
        found_missing_type,
        "Distinguish missing semantic metadata"
    );

    check(
        found_unknown,
        "Distinguish unknown serialized token"
    );

    check(
        found_unnamed,
        "Preserve unnamed class resolution diagnostic"
    );
}


void test_schema_profile_isolation()
{
    const SchemaLoader loader;

    SchemaLoadOptions legacy_options;

    legacy_options.profile =
        SchemaProfile::Re2LegacyReRsz56f45a8;

    const auto legacy =
        loader.load(
            profile_resolution_schema,
            legacy_options
        );

    const auto generic =
        loader.load(
            profile_resolution_schema
        );

    check(
        legacy.succeeded() &&
        generic.succeeded(),
        "Load identical schema with separate profiles"
    );

    if (
        !legacy.succeeded() ||
        !generic.succeeded()
    )
    {
        return;
    }

    check(
        generic.profile ==
            SchemaProfile::Unspecified,
        "Default load remains profile-independent"
    );

    check(
        generic.statistics.resolution
            .candidate_correction_count == 0,
        "Do not apply global candidate corrections"
    );

    check(
        generic.statistics.resolution
            .conflicting_metadata_count == 0,
        "Do not apply legacy conflict rules globally"
    );

    check(
        generic.statistics.resolution
            .reported_only_count == 5,
        "Generic profile recognizes reported tokens"
    );

    check(
        generic.statistics.resolution
            .opaque_data_count == 1,
        "Generic profile preserves opaque Data"
    );

    check(
        generic.statistics.resolution
            .unresolved_count == 1,
        "Generic profile preserves unknown tokens"
    );

    check(
        generic.statistics
            .resolution_diagnostics.size() == 1,
        "No legacy diagnostics leak into default load"
    );

    check(
        legacy.statistics.resolution
            .candidate_correction_count == 2,
        "Preserve independent legacy results"
    );
}


void test_unsupported_schema_profile()
{
    const SchemaLoader loader;

    SchemaLoadOptions options;

    options.profile =
        static_cast<SchemaProfile>(255);

    const auto result =
        loader.load(
            valid_schema,
            options
        );

    check(
        result.status ==
            SchemaLoadStatus::InvalidInput,
        "Reject unsupported schema profile"
    );

    check(
        !result.succeeded() &&
        !result.registry.has_value(),
        "Unsupported profile returns no registry"
    );

    check(
        !result.error_message.empty(),
        "Unsupported profile provides error message"
    );
}


void test_profile_aware_strict_mode()
{
    const SchemaLoader loader;

    SchemaLoadOptions options;

    options.profile =
        SchemaProfile::Re2LegacyReRsz56f45a8;

    options.reject_unknown_field_types = true;

    const auto rejected =
        loader.load(
            profile_resolution_schema,
            options
        );

    check(
        rejected.status ==
            SchemaLoadStatus::InvalidSchema,
        "Strict profile loading rejects unknown tokens"
    );

    check(
        !rejected.registry.has_value(),
        "Strict rejection exposes no partial registry"
    );

    check(
        rejected.error_message.find(
            "FutureEngineType"
        ) != std::string::npos,
        "Strict rejection identifies unknown token"
    );

    check(
        rejected.statistics.field_count == 0 &&
        rejected.statistics.resolution.total_count() == 0 &&
        rejected.statistics.resolution_diagnostics.empty(),
        "Strict failure exposes no partial statistics"
    );

    // Recognized tokens may still require
    // semantic investigation.
    //
    // Strict mode validates token recognition,
    // not verified binary representations.

    constexpr std::string_view recognized_schema =
    R"json(
    {
        "3000": {
            "name": "via.StrictProfileTest",
            "crc": "1234",
            "fields": [
                {
                    "name": "Candidate",
                    "type": "LineSegment",
                    "original_type": "via.OBB",
                    "size": 80,
                    "align": 16
                },
                {
                    "name": "Conflict",
                    "type": "LineSegment",
                    "original_type": "via.OBB",
                    "size": 32,
                    "align": 16
                },
                {
                    "name": "Opaque",
                    "type": "Data",
                    "size": 4,
                    "align": 4
                },
                {
                    "name": "Unresolved",
                    "type": "Point",
                    "size": 8,
                    "align": 4
                }
            ]
        }
    }
    )json";

    const auto accepted =
        loader.load(
            recognized_schema,
            options
        );

    check(
        accepted.succeeded(),
        "Strict mode accepts recognized metadata tokens"
    );

    if (accepted.succeeded())
    {
        check(
            accepted.statistics
                .unknown_field_count == 0,
            "All strict fixture tokens are recognized"
        );

        check(
            accepted.statistics.resolution
                .candidate_correction_count == 1 &&
            accepted.statistics.resolution
                .conflicting_metadata_count == 1 &&
            accepted.statistics.resolution
                .opaque_data_count == 1 &&
            accepted.statistics.resolution
                .unresolved_count == 1,
            "Strict token validation preserves semantic uncertainty"
        );
    }
}



void test_file_loading()
{
    const SchemaLoader loader;

    const auto empty_path_result =
        loader.load_file({});

    check(
        empty_path_result.status ==
            SchemaLoadStatus::InvalidInput,
        "Reject empty file path"
    );

    // Create an isolated temporary directory.
    // Never overwrite an existing user file.

    const auto timestamp =
        std::chrono::steady_clock::now()
            .time_since_epoch()
            .count();

    const auto directory =
        std::filesystem::temp_directory_path() /
        (
            "reclone-schema-test-" +
            std::to_string(timestamp)
        );

    if (!std::filesystem::create_directory(directory))
    {
        check(false, "Create temporary test directory");
        return;
    }

    struct TemporaryDirectory
    {
        std::filesystem::path path;

        ~TemporaryDirectory()
        {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    };

    const TemporaryDirectory cleanup{directory};

    const auto missing_result =
        loader.load_file(directory / "missing.json");

    check(
        missing_result.status ==
            SchemaLoadStatus::FileOpenError,
        "Reject missing schema file"
    );

    const auto file_path =
        directory / "schema.json";

    {
        std::ofstream stream(
            file_path,
            std::ios::binary
        );

        // Add valid trailing JSON whitespace to
        // exercise multiple file-reading chunks.

        stream << valid_schema;
        stream << std::string(70000, ' ');
        stream.close();

        if (!stream)
        {
            check(false, "Write temporary schema file");
            return;
        }
    }

    const auto result =
        loader.load_file(file_path);

    check(
        result.succeeded(),
        "Load schema from local JSON file"
    );

    if (result.succeeded())
    {
        check(
            result.registry->size() == 2,
            "Preserve imported file class count"
        );

        check(
            result.statistics.field_count == 2,
            "Preserve imported file field count"
        );
    }
    else
    {
        std::cerr << result.error_message << '\n';
    }
}

} // namespace

int main()
{
    std::cout << "REClone Schema Loader Tests\n\n";

    try
    {
test_valid_schema();
test_unknown_field_types();
test_extended_field_types();
test_invalid_json();
test_invalid_identifiers();
test_duplicate_definitions();
test_invalid_fields();

test_profile_aware_resolution();
test_schema_profile_isolation();
test_unsupported_schema_profile();
test_profile_aware_strict_mode();

test_file_loading();
    }
    catch (const std::exception& error)
    {
        std::cerr << "[FAIL] Unexpected exception: "
                  << error.what() << '\n';

        return 1;
    }

    std::cout << '\n';

    if (failures != 0)
    {
        std::cerr << failures
                  << " test(s) failed.\n";

        return 1;
    }

    std::cout << "All schema loader tests passed.\n";

    return 0;
}
