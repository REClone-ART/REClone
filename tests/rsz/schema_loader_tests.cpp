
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
        test_invalid_json();
        test_invalid_identifiers();
        test_duplicate_definitions();
        test_invalid_fields();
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
