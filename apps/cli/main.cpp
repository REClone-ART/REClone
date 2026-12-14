#include "reclone/rsz/schema/schema_loader.hpp"

#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string_view>

namespace
{

using namespace reclone::rsz::schema;

constexpr std::string_view RECLONE_VERSION = "0.1.0";

constexpr int EXIT_SUCCESS_CODE = 0;
constexpr int EXIT_ERROR_CODE = 1;
constexpr int EXIT_USAGE_CODE = 2;

void print_version()
{
    std::cout << "REClone v"
              << RECLONE_VERSION
              << '\n';
}

void print_help()
{
    print_version();

    std::cout
        << "Independent RE Engine-inspired format, "
        << "asset and runtime ecosystem\n\n"

        << "Usage:\n"
        << "  reclone --help\n"
        << "  reclone --version\n"
        << "  reclone schema inspect <file> [--strict]\n\n"

        << "Commands:\n"
        << "  schema inspect    Inspect RSZ JSON metadata\n\n"

        << "Options:\n"
        << "  --help            Display this help message\n"
        << "  --version         Display REClone version\n"
        << "  --strict          Reject unknown field types\n\n"

        << "Examples:\n"
        << "  reclone schema inspect rszre2.json\n"
        << "  reclone schema inspect rszre4.json --strict\n";
}

std::string_view status_name(
    SchemaLoadStatus status
)
{
    switch (status)
    {
        case SchemaLoadStatus::Success:
            return "Success";

        case SchemaLoadStatus::InvalidInput:
            return "InvalidInput";

        case SchemaLoadStatus::FileOpenError:
            return "FileOpenError";

        case SchemaLoadStatus::FileReadError:
            return "FileReadError";

        case SchemaLoadStatus::InvalidJson:
            return "InvalidJson";

        case SchemaLoadStatus::InvalidSchema:
            return "InvalidSchema";

        case SchemaLoadStatus::DuplicateTypeId:
            return "DuplicateTypeId";

        case SchemaLoadStatus::DuplicateClassName:
            return "DuplicateClassName";

        case SchemaLoadStatus::ParseError:
            return "ParseError";
    }

    return "UnknownStatus";
}

// Print detailed metadata for every unrecognized
// serialized RSZ field.
//
// Diagnostic reporting must not modify the
// original schema metadata or infer binary layouts.

void print_unknown_field_diagnostics(
    const SchemaLoadStatistics& statistics
)
{
    if (statistics.unknown_fields.empty())
    {
        return;
    }

    std::cout
        << "\nUnknown RSZ Field Diagnostics\n"
        << "========================================\n"
        << "Diagnostic entries: "
        << statistics.unknown_fields.size()
        << "\n\n";

    std::size_t diagnostic_index = 0;

    for (const auto& field : statistics.unknown_fields)
    {
        ++diagnostic_index;

        std::cout
            << "Unknown field #"
            << diagnostic_index
            << '\n'

            << "  Class type ID: 0x"
            << std::uppercase
            << std::hex
            << std::setw(8)
            << std::setfill('0')
            << field.class_type_id
            << std::dec
            << std::nouppercase
            << std::setfill(' ')
            << '\n'

            << "  Class name: "
            << std::quoted(field.class_name)
            << '\n'

            << "  Field index: "
            << field.field_index
            << '\n'

            << "  Field name: "
            << std::quoted(field.field_name)
            << '\n'

            << "  Serialized type: "
            << std::quoted(field.type_name)
            << '\n'

            << "  Original type: "
            << std::quoted(field.original_type_name)
            << '\n'

            << "  Size: "
            << field.size
            << " bytes\n"

            << "  Alignment: "
            << field.alignment
            << '\n'

            << "  Array: "
            << (field.is_array ? "Yes" : "No")
            << '\n'

            << "  Native: "
            << (field.is_native ? "Yes" : "No")
            << '\n'

            << "----------------------------------------\n";
    }

    std::cout << '\n';
}

int inspect_schema(
    const std::filesystem::path& path,
    bool strict
)
{
    SchemaLoader loader;
    SchemaLoadOptions options;

    options.reject_unknown_field_types = strict;

    print_version();

    std::cout
        << "\nRSZ Schema Inspector\n"
        << "------------------------------\n"
        << "File: " << path << '\n'
        << "Strict mode: "
        << (strict ? "Enabled" : "Disabled")
        << "\n\n";

    const auto result =
        loader.load_file(path, options);

    if (!result.succeeded())
    {
        std::cerr
            << "Schema loading failed.\n"
            << "Status: "
            << status_name(result.status)
            << '\n'
            << "Error: "
            << result.error_message
            << '\n';

        return EXIT_ERROR_CODE;
    }

    const auto& statistics = result.statistics;
    const auto& registry = *result.registry;

    std::cout
        << "Status: Success\n"

        << "Registered classes: "
        << registry.size()
        << '\n'

        << "Serialized fields: "
        << statistics.field_count
        << '\n'

        << "Unknown field types: "
        << statistics.unknown_field_count
        << '\n'

        << "Recognized field types: "
        << statistics.field_count
            - statistics.unknown_field_count
        << "\n\n";

    if (statistics.unknown_field_count > 0)
    {
        std::cout
            << "Warning: The schema contains unknown "
            << "serialized field types.\n"
            << "Original type tokens have been preserved.\n";

        print_unknown_field_diagnostics(
            statistics
        );
    }

    std::cout
        << "Schema metadata successfully loaded.\n";

    return EXIT_SUCCESS_CODE;
}

} // namespace

int main(int argc, char* argv[])
{
    try
    {
        if (argc == 1)
        {
            print_help();
            return EXIT_SUCCESS_CODE;
        }

        const std::string_view command = argv[1];

        if (argc == 2)
        {
            if (
                command == "--help" ||
                command == "-h"
            )
            {
                print_help();
                return EXIT_SUCCESS_CODE;
            }

            if (
                command == "--version" ||
                command == "-v"
            )
            {
                print_version();
                return EXIT_SUCCESS_CODE;
            }
        }

        if (command == "schema")
        {
            if (
                argc < 4 ||
                argc > 5 ||
                std::string_view(argv[2]) != "inspect"
            )
            {
                std::cerr
                    << "Usage: reclone schema inspect "
                    << "<file> [--strict]\n";

                return EXIT_USAGE_CODE;
            }

            bool strict = false;

            if (argc == 5)
            {
                if (
                    std::string_view(argv[4]) != "--strict"
                )
                {
                    std::cerr
                        << "Unknown option: "
                        << argv[4]
                        << '\n';

                    return EXIT_USAGE_CODE;
                }

                strict = true;
            }

            return inspect_schema(
                std::filesystem::path(argv[3]),
                strict
            );
        }

        std::cerr
            << "Unknown command or invalid arguments.\n"
            << "Use reclone --help for available commands.\n";

        return EXIT_USAGE_CODE;
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "Fatal error: "
            << error.what()
            << '\n';

        return EXIT_ERROR_CODE;
    }
}
