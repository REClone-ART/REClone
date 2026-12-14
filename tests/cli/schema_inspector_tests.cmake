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

message(STATUS "All REClone CLI integration tests passed")
