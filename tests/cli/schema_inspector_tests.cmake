cmake_minimum_required(VERSION 3.20)

# REClone CLI integration tests.

if(NOT DEFINED RECLONE_CLI)
    message(FATAL_ERROR "RECLONE_CLI is not defined")
endif()

if(NOT EXISTS "${RECLONE_CLI}")
    message(FATAL_ERROR "REClone executable not found")
endif()

if(NOT DEFINED TEST_DIRECTORY)
    message(FATAL_ERROR "TEST_DIRECTORY is not defined")
endif()

file(MAKE_DIRECTORY "${TEST_DIRECTORY}")

# Synthetic schema fixtures.

set(VALID_SCHEMA "${TEST_DIRECTORY}/valid schema.json")
set(UNKNOWN_SCHEMA "${TEST_DIRECTORY}/unknown.json")
set(INVALID_SCHEMA "${TEST_DIRECTORY}/invalid.json")
set(MISSING_SCHEMA "${TEST_DIRECTORY}/missing.json")

file(WRITE "${VALID_SCHEMA}" [=[
{
    "12345678": {
        "name": "via.TestObject",
        "crc": "abcdef01",
        "fields": [
            {
                "name": "Value",
                "type": "U32",
                "original_type": "System.UInt32",
                "align": 4,
                "size": 4,
                "array": false,
                "native": false
            }
        ]
    }
}
]=])

file(WRITE "${UNKNOWN_SCHEMA}" [=[
{
    "12345678": {
        "name": "via.UnknownObject",
        "crc": "abcdef01",
        "fields": [
            {
                "name": "Value",
                "type": "FutureEngineType",
                "original_type": "via.FutureType",
                "align": 8,
                "size": 16,
                "array": true,
                "native": true
            }
        ]
    }
}
]=])

file(WRITE "${INVALID_SCHEMA}" "{invalid json")

if(EXISTS "${MISSING_SCHEMA}")
    message(FATAL_ERROR
        "Missing-file fixture unexpectedly exists"
    )
endif()

# Execute a CLI command and validate its exact exit code
# and expected standard output/error messages.

function(run_cli_test
    test_name
    expected_exit
    expected_stdout
    expected_stderr
)
    execute_process(
        COMMAND "${RECLONE_CLI}" ${ARGN}

        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr

        TIMEOUT 30
    )

    if(NOT "${exit_code}" STREQUAL "${expected_exit}")
        message(FATAL_ERROR
            "${test_name}: Unexpected exit code\n"
            "Expected: ${expected_exit}\n"
            "Actual: ${exit_code}\n"
            "stdout: ${stdout}\n"
            "stderr: ${stderr}"
        )
    endif()

    if(NOT "${expected_stdout}" STREQUAL "")
        string(FIND
            "${stdout}"
            "${expected_stdout}"
            stdout_position
        )

        if(stdout_position EQUAL -1)
            message(FATAL_ERROR
                "${test_name}: Missing expected output\n"
                "Expected: ${expected_stdout}\n"
                "Actual: ${stdout}"
            )
        endif()
    endif()

    if(NOT "${expected_stderr}" STREQUAL "")
        string(FIND
            "${stderr}"
            "${expected_stderr}"
            stderr_position
        )

        if(stderr_position EQUAL -1)
            message(FATAL_ERROR
                "${test_name}: Missing expected error\n"
                "Expected: ${expected_stderr}\n"
                "Actual: ${stderr}"
            )
        endif()
    endif()

    message(STATUS "[PASS] ${test_name}")
endfunction()

# Validate the complete unknown field diagnostic
# report using a single CLI execution.

function(test_unknown_field_diagnostics)
    execute_process(
        COMMAND "${RECLONE_CLI}"
            schema inspect "${UNKNOWN_SCHEMA}"

        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr

        TIMEOUT 30
    )

    if(NOT "${exit_code}" STREQUAL "0")
        message(FATAL_ERROR
            "Unknown field diagnostic inspection failed\n"
            "Exit code: ${exit_code}\n"
            "stdout: ${stdout}\n"
            "stderr: ${stderr}"
        )
    endif()

    set(expected_diagnostics
        "Status: Success"
        "Registered classes: 1"
        "Serialized fields: 1"
        "Unknown field types: 1"
        "Recognized field types: 0"
        "Unknown RSZ Field Diagnostics"
        "Diagnostic entries: 1"
        "Unknown field #1"
        "Class type ID: 0x12345678"
        "Class name: \"via.UnknownObject\""
        "Field index: 0"
        "Field name: \"Value\""
        "Serialized type: \"FutureEngineType\""
        "Original type: \"via.FutureType\""
        "Size: 16 bytes"
        "Alignment: 8"
        "Array: Yes"
        "Native: Yes"
        "Schema metadata successfully loaded."
    )

    foreach(expected IN LISTS expected_diagnostics)
        string(FIND
            "${stdout}"
            "${expected}"
            diagnostic_position
        )

        if(diagnostic_position EQUAL -1)
            message(FATAL_ERROR
                "Missing unknown field diagnostic\n"
                "Expected: ${expected}\n"
                "Actual: ${stdout}"
            )
        endif()
    endforeach()

    message(STATUS
        "[PASS] Complete unknown field diagnostics"
    )
endfunction()

# Known schemas must not produce an unknown
# field diagnostic section.

function(test_known_schema_without_diagnostics)
    execute_process(
        COMMAND "${RECLONE_CLI}"
            schema inspect "${VALID_SCHEMA}"

        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr

        TIMEOUT 30
    )

    if(NOT "${exit_code}" STREQUAL "0")
        message(FATAL_ERROR
            "Known schema inspection failed\n"
            "Exit code: ${exit_code}\n"
            "stdout: ${stdout}\n"
            "stderr: ${stderr}"
        )
    endif()

    string(FIND
        "${stdout}"
        "Unknown field types: 0"
        zero_unknown_position
    )

    if(zero_unknown_position EQUAL -1)
        message(FATAL_ERROR
            "Known schema must report zero unknown fields\n"
            "Actual: ${stdout}"
        )
    endif()

    string(FIND
        "${stdout}"
        "Unknown RSZ Field Diagnostics"
        diagnostic_position
    )

    if(NOT diagnostic_position EQUAL -1)
        message(FATAL_ERROR
            "Known schema produced unexpected diagnostics\n"
            "Actual: ${stdout}"
        )
    endif()

    message(STATUS
        "[PASS] Known schema without unknown diagnostics"
    )
endfunction()

# Help and version commands.

run_cli_test(
    "Default help"
    0
    "Usage:"
    ""
)

run_cli_test(
    "Help command"
    0
    "Usage:"
    ""
    --help
)

run_cli_test(
    "Short help command"
    0
    "Usage:"
    ""
    -h
)

run_cli_test(
    "Version command"
    0
    "REClone v0.1.0"
    ""
    --version
)

# Valid schema inspection.

run_cli_test(
    "Inspect valid schema"
    0
    "Registered classes: 1"
    ""
    schema inspect "${VALID_SCHEMA}"
)

run_cli_test(
    "Inspect serialized field count"
    0
    "Serialized fields: 1"
    ""
    schema inspect "${VALID_SCHEMA}"
)

run_cli_test(
    "Inspect recognized field count"
    0
    "Recognized field types: 1"
    ""
    schema inspect "${VALID_SCHEMA}"
)

run_cli_test(
    "Inspect valid schema in strict mode"
    0
    "Status: Success"
    ""
    schema inspect "${VALID_SCHEMA}" --strict
)

test_known_schema_without_diagnostics()

# Unknown field types and diagnostic reporting.

run_cli_test(
    "Preserve unknown field type"
    0
    "Unknown field types: 1"
    ""
    schema inspect "${UNKNOWN_SCHEMA}"
)

test_unknown_field_diagnostics()

run_cli_test(
    "Reject unknown field type in strict mode"
    1
    ""
    "Status: InvalidSchema"
    schema inspect "${UNKNOWN_SCHEMA}" --strict
)

run_cli_test(
    "Report unsupported serialized field token"
    1
    ""
    "Unsupported RSZ field type: FutureEngineType"
    schema inspect "${UNKNOWN_SCHEMA}" --strict
)

# Invalid input.

run_cli_test(
    "Reject malformed JSON"
    1
    ""
    "Status: InvalidJson"
    schema inspect "${INVALID_SCHEMA}"
)

run_cli_test(
    "Reject missing schema file"
    1
    ""
    "Status: FileOpenError"
    schema inspect "${MISSING_SCHEMA}"
)

# Invalid command-line arguments.

run_cli_test(
    "Reject unknown command"
    2
    ""
    "Unknown command"
    unknown-command
)

run_cli_test(
    "Reject incomplete schema command"
    2
    ""
    "Usage:"
    schema inspect
)

run_cli_test(
    "Reject unknown schema option"
    2
    ""
    "Unknown option:"
    schema inspect "${VALID_SCHEMA}" --invalid
)

# ========================================
# Profile-aware schema inspection tests
# ========================================

set(RE2_PROFILE "re2-legacy-re-rsz-56f45a8")

set(PROFILE_SCHEMA
    "${TEST_DIRECTORY}/profile schema.json"
)

# Synthetic metadata fixture containing
# all five resolution status categories.
#
# This fixture tests metadata interpretation,
# not actual RE2 binary compatibility.

file(WRITE "${PROFILE_SCHEMA}" [=[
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
                "size": 4,
                "align": 4
            },
            {
                "name": "MissingOriginalType",
                "type": "Point",
                "size": 8,
                "align": 4,
                "array": true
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
                "align": 16
            }
        ]
    }
}
]=])


# Validate required output without relying on
# platform-specific line endings.

function(require_output
    test_name
    actual_output
    expected_text
)
    string(FIND
        "${actual_output}"
        "${expected_text}"
        output_position
    )

    if(output_position EQUAL -1)
        message(FATAL_ERROR
            "${test_name}: Missing expected output\n"
            "Expected: ${expected_text}\n"
            "Actual: ${actual_output}"
        )
    endif()
endfunction()


# Validate that unwanted output is absent.

function(require_absent_output
    test_name
    actual_output
    unexpected_text
)
    string(FIND
        "${actual_output}"
        "${unexpected_text}"
        output_position
    )

    if(NOT output_position EQUAL -1)
        message(FATAL_ERROR
            "${test_name}: Unexpected output\n"
            "Unexpected: ${unexpected_text}\n"
            "Actual: ${actual_output}"
        )
    endif()
endfunction()


# Validate profile discovery and expected provenance.

function(test_schema_profiles)
    execute_process(
        COMMAND "${RECLONE_CLI}"
            schema profiles

        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr

        TIMEOUT 30
    )

    if(NOT "${exit_code}" STREQUAL "0")
        message(FATAL_ERROR
            "Schema profile discovery failed\n"
            "Exit code: ${exit_code}\n"
            "stdout: ${stdout}\n"
            "stderr: ${stderr}"
        )
    endif()

    set(expected_output
        "Supported RSZ Schema Profiles"
        "Profile: unspecified"
        "Profile: re2-legacy-re-rsz-56f45a8"
        "Game: Resident Evil 2 Remake"
        "Variant: Non-ray-tracing"
        "Source: alphazolam/RE_RSZ"
        "Filename: rszre2.json"
        "Expected revision: 56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e"
        "Expected SHA-256: 62a7daea53b4a47636e024682c903583ba145b447a2ad96b02c51f1d7a4c96b1"
        "Profiles must be selected explicitly."
        "Expected provenance does not prove file identity."
    )

    foreach(expected IN LISTS expected_output)
        require_output(
            "Schema profile discovery"
            "${stdout}"
            "${expected}"
        )
    endforeach()

    message(STATUS
        "[PASS] Schema profile discovery and provenance"
    )
endfunction()


# Validate profile-aware statistics.
#
# Strict token recognition must not reject
# candidate corrections, conflicting metadata,
# opaque Data or recognized unresolved fields.

function(test_profile_resolution_statistics)
    execute_process(
        COMMAND "${RECLONE_CLI}"
            schema inspect "${PROFILE_SCHEMA}"
            --strict
            --profile "${RE2_PROFILE}"

        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr

        TIMEOUT 30
    )

    if(NOT "${exit_code}" STREQUAL "0")
        message(FATAL_ERROR
            "Profile-aware schema inspection failed\n"
            "Exit code: ${exit_code}\n"
            "stdout: ${stdout}\n"
            "stderr: ${stderr}"
        )
    endif()

    set(expected_output
        "Strict mode: Enabled"
        "Profile: re2-legacy-re-rsz-56f45a8"
        "Input provenance verified: No"
        "Status: Success"
        "Registered classes: 2"
        "Serialized fields: 6"
        "Unknown field types: 0"
        "Recognized field types: 6"
        "RSZ Field Resolution Statistics"
        "Reported-only fields: 1"
        "Candidate corrections: 2"
        "Conflicting metadata: 1"
        "Opaque Data fields: 1"
        "Unresolved fields: 1"
        "Total classified fields: 6"
        "Fields requiring semantic research: 5"
        "Resolution diagnostic entries: 4"
        "Metadata recognition does not verify binary layouts."
        "Candidate corrections are provisional."
        "Schema metadata successfully loaded."
    )

    foreach(expected IN LISTS expected_output)
        require_output(
            "Profile resolution statistics"
            "${stdout}"
            "${expected}"
        )
    endforeach()

    require_absent_output(
        "Optional resolution details"
        "${stdout}"
        "RSZ Field Resolution Diagnostics"
    )

    require_absent_output(
        "Recognized schema tokens"
        "${stdout}"
        "Unknown RSZ Field Diagnostics"
    )

    message(STATUS
        "[PASS] Profile-aware resolution statistics"
    )
endfunction()


# Validate detailed resolution diagnostics,
# including preservation of original metadata.

function(test_profile_resolution_details)
    execute_process(
        COMMAND "${RECLONE_CLI}"
            schema inspect "${PROFILE_SCHEMA}"
            --resolution-details
            --profile "${RE2_PROFILE}"

        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr

        TIMEOUT 30
    )

    if(NOT "${exit_code}" STREQUAL "0")
        message(FATAL_ERROR
            "Detailed resolution inspection failed\n"
            "Exit code: ${exit_code}\n"
            "stdout: ${stdout}\n"
            "stderr: ${stderr}"
        )
    endif()

    set(expected_output
        "RSZ Field Resolution Diagnostics"
        "Resolution entries: 4"
        "Resolution entry #1"
        "Resolution entry #4"
        "Class type ID: 0x00001000"
        "Class type ID: 0x00002000"
        "Class name: \"via.ProfileTest\""
        "Class name: \"\""
        "Field name: \"BoundingBox\""
        "Field name: \"ConflictingBox\""
        "Field name: \"MissingOriginalType\""
        "Field name: \"LineValue\""
        "Serialized type: \"LineSegment\""
        "Original type: \"via.OBB\""
        "Size: 80 bytes"
        "Alignment: 16"
        "Array: Yes"
        "Native: No"
        "Resolution status: CandidateCorrection"
        "Resolution status: ConflictingMetadata"
        "Resolution status: Unresolved"
        "Reported kind: LineSegment"
        "Candidate kind: Obb"
        "Candidate kind: LineSegment"
        "Candidate kind: None"
        "Binary layout verified: No"
    )

    foreach(expected IN LISTS expected_output)
        require_output(
            "Detailed field resolution"
            "${stdout}"
            "${expected}"
        )
    endforeach()

    require_absent_output(
        "Opaque Data diagnostic suppression"
        "${stdout}"
        "Field name: \"OpaqueValue\""
    )

    require_absent_output(
        "Reported-only diagnostic suppression"
        "${stdout}"
        "Field name: \"KnownValue\""
    )

    message(STATUS
        "[PASS] Detailed field resolution diagnostics"
    )
endfunction()


# Validate that legacy corrections are never
# applied without an explicitly selected profile.

function(test_generic_profile_isolation)
    execute_process(
        COMMAND "${RECLONE_CLI}"
            schema inspect "${PROFILE_SCHEMA}"
            --resolution-details

        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr

        TIMEOUT 30
    )

    if(NOT "${exit_code}" STREQUAL "0")
        message(FATAL_ERROR
            "Generic schema inspection failed\n"
            "Exit code: ${exit_code}\n"
            "stdout: ${stdout}\n"
            "stderr: ${stderr}"
        )
    endif()

    set(expected_output
        "Profile: unspecified"
        "Profile-specific corrections: Disabled"
        "Registered classes: 2"
        "Serialized fields: 6"
        "Unknown field types: 0"
        "Recognized field types: 6"
        "Reported-only fields: 5"
        "Candidate corrections: 0"
        "Conflicting metadata: 0"
        "Opaque Data fields: 1"
        "Unresolved fields: 0"
        "Total classified fields: 6"
        "Fields requiring semantic research: 1"
        "Resolution diagnostic entries: 0"
    )

    foreach(expected IN LISTS expected_output)
        require_output(
            "Generic profile isolation"
            "${stdout}"
            "${expected}"
        )
    endforeach()

    require_absent_output(
        "Generic profile isolation"
        "${stdout}"
        "RSZ Field Resolution Diagnostics"
    )

    message(STATUS
        "[PASS] Generic profile isolation"
    )
endfunction()


# Execute profile-related integration tests.

test_schema_profiles()

test_profile_resolution_statistics()

test_profile_resolution_details()

test_generic_profile_isolation()


# Validate explicit selection of the generic profile.

run_cli_test(
    "Explicit unspecified profile"
    0
    "Profile: unspecified"
    ""
    schema inspect "${PROFILE_SCHEMA}"
    --profile unspecified
)

run_cli_test(
    "Explicit generic profile disables corrections"
    0
    "Candidate corrections: 0"
    ""
    schema inspect "${PROFILE_SCHEMA}"
    --profile unspecified
)


# Validate that option ordering does not
# affect successful schema inspection.

run_cli_test(
    "Accept profile before strict option"
    0
    "Candidate corrections: 2"
    ""
    schema inspect "${PROFILE_SCHEMA}"
    --profile "${RE2_PROFILE}"
    --strict
)

run_cli_test(
    "Accept strict before profile option"
    0
    "Candidate corrections: 2"
    ""
    schema inspect "${PROFILE_SCHEMA}"
    --strict
    --profile "${RE2_PROFILE}"
)


# Strict mode must continue rejecting
# genuinely unrecognized serialized tokens.

run_cli_test(
    "Reject unknown token with legacy profile"
    1
    ""
    "Unsupported RSZ field type: FutureEngineType"
    schema inspect "${UNKNOWN_SCHEMA}"
    --profile "${RE2_PROFILE}"
    --strict
)


# Validate invalid and duplicate options.

run_cli_test(
    "Reject unknown schema profile"
    2
    ""
    "Unknown schema profile:"
    schema inspect "${PROFILE_SCHEMA}"
    --profile unsupported-profile
)

run_cli_test(
    "Reject missing profile argument"
    2
    ""
    "Missing profile name after --profile"
    schema inspect "${PROFILE_SCHEMA}"
    --profile
)

run_cli_test(
    "Reject option used as profile argument"
    2
    ""
    "Missing profile name after --profile"
    schema inspect "${PROFILE_SCHEMA}"
    --profile --strict
)

run_cli_test(
    "Reject duplicate profile selection"
    2
    ""
    "Duplicate option: --profile"
    schema inspect "${PROFILE_SCHEMA}"
    --profile "${RE2_PROFILE}"
    --profile unspecified
)

run_cli_test(
    "Reject duplicate strict option"
    2
    ""
    "Duplicate option: --strict"
    schema inspect "${PROFILE_SCHEMA}"
    --strict --strict
)

run_cli_test(
    "Reject duplicate resolution details option"
    2
    ""
    "Duplicate option: --resolution-details"
    schema inspect "${PROFILE_SCHEMA}"
    --resolution-details
    --resolution-details
)

run_cli_test(
    "Reject unexpected profiles argument"
    2
    ""
    "Usage:"
    schema profiles unexpected
)

run_cli_test(
    "Reject unsupported schema subcommand"
    2
    ""
    "Usage:"
    schema unsupported
)


# Validate updated help documentation.

run_cli_test(
    "Help documents schema profiles"
    0
    "reclone schema profiles"
    ""
    --help
)

run_cli_test(
    "Help documents profile selection"
    0
    "--profile <name>"
    ""
    --help
)

run_cli_test(
    "Help documents resolution details"
    0
    "--resolution-details"
    ""
    --help
)


set(REASY_SCHEMA "${TEST_DIRECTORY}/reasy.json")
file(WRITE "${REASY_SCHEMA}" [=[
{
    "metadata": {"complete":false, "resources_identified":true, "fields":[]},
    "1": {"name":"Child", "crc":1, "fields":[], "parent":"Base"},
    "2": {"name":"Base", "crc":2, "fields":[], "parent":"Missing"}
}
]=])

foreach(label IN ITEMS "Schema format: reasy" "Registered classes: 2"
        "Declared parent links: 2" "Missing parent targets: 1")
    run_cli_test("REasy ${label}" 0 "${label}" ""
        schema inspect "${REASY_SCHEMA}" --strict --format reasy)
endforeach()
run_cli_test("Plain class map" 0 "Schema format: re-rsz" ""
    schema inspect "${VALID_SCHEMA}" --format re-rsz)
run_cli_test("Header requires explicit opt-in" 1 "" "Schema loading failed"
    schema inspect "${REASY_SCHEMA}")
run_cli_test("No format guessing" 2 "" "Unknown schema format"
    schema inspect "${VALID_SCHEMA}" --format auto)
run_cli_test("Missing format" 2 "" "Missing format"
    schema inspect "${VALID_SCHEMA}" --format --strict)
run_cli_test("Duplicate format" 2 "" "Duplicate option: --format"
    schema inspect "${VALID_SCHEMA}" --format reasy --format re-rsz)
run_cli_test("No mixed policy" 2 "" "REasy requires the unspecified profile"
    schema inspect "${VALID_SCHEMA}" --profile re2-legacy-re-rsz-56f45a8 --format reasy)

set(LEGACY_SCHEMA "${TEST_DIRECTORY}/legacy.json")
file(WRITE "${LEGACY_SCHEMA}" [=[
{
    "metadata":{"comment":"check arrays","fields":[]},
    "1":{"name":"Shared","crc":1,"fields":[]},
    "2":{"name":"Shared","crc":2,"fields":[]},
    "3":{"name":"Child","parent":"Shared","crc":3,"fields":[]}
}
]=])
run_cli_test("Research opt-in" 0 "Ambiguous parent targets: 1" ""
    schema inspect "${LEGACY_SCHEMA}" --format reasy --research --strict)
run_cli_test("Reject legacy defaults" 1 "" "Schema loading failed"
    schema inspect "${LEGACY_SCHEMA}" --format reasy)
run_cli_test("Reject research on RE_RSZ" 2 "" "requires --format reasy"
    schema inspect "${VALID_SCHEMA}" --research)
run_cli_test("Reject duplicate research" 2 "" "Duplicate option: --research"
    schema inspect "${REASY_SCHEMA}" --format reasy --research --research)

message(STATUS
    "All REClone CLI integration tests passed"
)
