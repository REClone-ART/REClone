#include "asset_io.hpp"
#include "asset_command.hpp"
#include "offline_data.hpp"
#include "scene_inspector.hpp"
#include "resource_command.hpp"
#include "reference_command.hpp"
#include "user_inspector.hpp"
#include "reclone/rsz/schema/schema_loader.hpp"

#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string_view>

namespace
{

using namespace reclone::rsz::schema;

constexpr std::string_view RECLONE_VERSION =
    "0.1.0";

constexpr int EXIT_SUCCESS_CODE = 0;
constexpr int EXIT_ERROR_CODE = 1;
constexpr int EXIT_USAGE_CODE = 2;

constexpr SchemaProfile supported_profiles[]{
    SchemaProfile::Re2LegacyReRsz56f45a8
};


void print_version()
{
    std::cout
        << "REClone v"
        << RECLONE_VERSION
        << '\n';
}


void print_schema_usage(std::ostream& stream)
{
    stream
        << "Usage:\n"
        << "  reclone schema profiles\n"
        << "  reclone schema inspect <file>"
        << " [--strict]"
        << " [--format <re-rsz|reasy>] [--research]"
        << " [--profile <name>]"
        << " [--resolution-details]\n";
}


void print_help()
{
    print_version();

    std::cout
        << "REClone is a C++20 game engine in development inspired by RE Engine.\n\n"

        << "Usage:\n"
        << "  reclone --help\n"
        << "  reclone --version\n"
        << "  reclone cfil inspect|copy|create|edit ...\n"
        << "  reclone tex inspect|pair|copy|replace|create-rgba8|create-level ... [--storage inline|stored]\n"
        << "  reclone tex pair LOW HIGH [--layout]  (layout for three-mip RE3 pairs or supported arrays)\n"
        << "  reclone tex compare LOW HIGH --profile <re3-legacy|re3-rt>\n"
        << "  reclone tex compare-array LOW HIGH --profile re3-rt\n"
        << "  reclone tex compare-overlap LOW HIGH --profile re3-rt\n"
        << "  reclone asset constraints JCNS --mesh MESH --profile re2-legacy [--delta BONE X Y Z W]\n"
        << "  reclone asset pose MOT --mesh MESH --profile <re3-legacy|re3-rt> --frame N [--slot N] [--part MESH ...] [--vertex N]\n"
        << "  reclone asset assemble BODY --profile re2-legacy --lod N --part MESH [--part MESH ...]\n"
        << "  reclone asset render MESH --material MDF --profile re2-legacy --x64 DIR --output PNG\n"
        << "  reclone asset sample <file.mot.78|file.motlist.99|file.mot.492|file.motlist.524> --profile <re3-legacy|re3-rt> --frame <number> [--slot N]\n"
        << "  reclone asset directory <file> --profile <re2-legacy|re3-legacy> [--mesh <file>]\n"
        << "  reclone asset directory <file.mot.492|file.motlist.524> --profile re3-rt [--mesh MESH (standalone only)]\n"
        << "  reclone asset directory <file.mmtr.2109101635> --profile re3-rt\n"
        << "  reclone asset mmtr MEMBER --profile sf6-reasy\n"
        << "  reclone asset mmtr [MEMBER] --profile sf6-reasy --stm DIR --material MDF --row N [--trace-ps TARGET PROGRAM [--trace-sampler-heap] [--trace-resource-heap]]\n"
        << "  reclone asset mmtrs FAMILY --profile sf6-reasy [--stm DIR [--material MDF --row N [--inspect-members | --level L --member FILE [--trace-ps TARGET PROGRAM [--trace-sampler-heap] [--trace-resource-heap]]]]]\n"
        << "  reclone asset skeleton <file> --profile <re2-legacy|re3-legacy|re3-rt> [--vertex <index>] [--material <file.mdf2.21> [--stm DIR] (RT only)]\n"
        << "  reclone asset materials <file.mdf2.21> --profile <re2-rt|re3-rt|re7-rt> [--layout | --stm DIR (RE3 RT)]\n"
        << "  reclone asset materials <file.mdf2.19|file.mdf2.23> --profile <re8|mhrise> [--layout]\n"
        << "  reclone asset materials <file.mdf2.31> --profile <sf6-viewer|sf6-reasy> --layout\n"
        << "  reclone asset materials --profiles\n"
        << "  reclone asset materials MDF --profile PROFILE --layout\n"
        << "  reclone asset materials <file.mdf2.13> --profile re3-legacy [--layout]\n"
        << "  reclone asset set-parameter MDF --profile <re2-legacy|re3-legacy|re3-rt|dmc5> --material NAME --property KEY --component N --value FLOAT --output NEW_MDF\n"
        << "  reclone asset inspect <file.mesh.1902042334> --material <file.mdf2.13> --profile re3-legacy [--vertex <index>]\n"
        << "  reclone asset create-materials SPEC.json --profile <re2-legacy|dmc5> --output NEW.mdf2.10\n"
        << "  reclone asset create-materials SPEC.json --profile re3-legacy --output NEW.mdf2.13\n"
        << "  reclone asset materials <file.mdf2.10> --profile dmc5 [--layout]\n"
        << "  reclone asset inspect <file.mesh.1808282334> --material <file.mdf2.10> --profile dmc5 [--vertex N] [--triangle N]\n"
        << "  reclone asset set-triangle MESH --material MDF --profile dmc5 --triangle N --indices I J K --output NEW_MESH\n"
        << "  reclone asset materials <file.mdf2.10> --profile re2-legacy [--layout | --x64 <dir>]\n"
        << "  reclone asset inspect <file.mesh.1808312334> --material <file.mdf2.10> --profile re2-legacy [--vertex <index>] [--x64 <dir>]\n"
        << "  reclone metadata tables [--game <game>] [--revision <sha>]\n"
        << "  reclone metadata table --name <table> [--game <game>] [--revision <sha>] [--pointer <path>] [--root <dir>]\n"
        << "  reclone metadata config --game <game> [--root <dir>]\n"
        << "  reclone metadata motion --game <game> [--root <dir>]\n"
        << "  reclone metadata sound --game <game> [--source <id>] [--root <dir>]\n"
        << "  reclone metadata games\n"
        << "  reclone metadata identify <file.type.version> [--root <dir>]\n"
        << "  reclone metadata identify --resource-version <number>\n"
        << "  reclone metadata texture <file.tex.10> [--streaming <file.tex.10>]\n"
        << "  reclone metadata render --game <game> [--pass <name>] [--texture <code>] [--rgb R,G,B] [--root <dir>]\n"
        << "  reclone metadata behavior --game <game> --class <name> [--root <dir>]\n"
        << "  reclone metadata clip --game <game> [--class <name>] [--root <dir>]\n"
        << "  reclone metadata inspect --game <game> [--root <dir>] [--class <name>] [--enum <name>]\n"
        << "  reclone reference inspect <root|--bundled> --profile re3-legacy [--lookup <name>]\n"
        << "  reclone reference inspect <root|--bundled> --game <key> [--lookup <name>]\n"
        << "  reclone reference verify <root|--bundled>\n"
        << "  reclone resource formats [--game <key>]\n"
        << "  reclone resource profiles\n"
        << "  reclone resource list --profile <id> [--stm <dir> | --x64 <dir>] [--pak <file>] [--names <list> | --bundled-names]\n"
        << "    [--offset <index>] [--limit <count>]\n"
        << "  reclone resource <inspect|extract|deps> <path> --profile <id>\n"
        << "    [--stm <dir> | --x64 <dir>] [--pak <file>] [--names <list> | --bundled-names] [--prefer-last] [--max-bytes <n>]\n"
        << "    [--scene [--bundled] [--fields] [--graph]] [--rank-fields <reasy-json>] [--output <new-file>] [--expect-sha256 <digest>]\n"
        << "  reclone scene inspect <file> --profile re3-legacy [--catalog <validation-dir> | [--bundled] [--fields] [--graph]] [--json]\n"
        << "  reclone user inspect <file> --profile re3-legacy"
        << " [--catalog <validation-dir>] [--rank-fields <reasy-json> | --bundled-rank] [--json]\n"
        << "  reclone user export <file> --profile re3-legacy --rank-fields <reasy-json>\n"
        << "    --expect-sha256 <digest> --output <new-file> [--set <instance> <ordinal>\n"
        << "    <index|-> <name> <kind> <old-bits> <value> | --restore <digest> <selector...>]\n"
        << "  reclone schema profiles\n"
        << "  reclone schema inspect <file>"
        << " [--strict]"
        << " [--format <re-rsz|reasy>] [--research]"
        << " [--profile <name>]"
        << " [--resolution-details]\n\n"

        << "Commands:\n"
        << "  metadata inspect  Inspect offline schemas, scene hints and game-specific resources\n"
        << "  reference inspect Verify game reference files and look up exact metadata names\n"
        << "  resource          Index local STM, x64 or plain PAK 4.0 sources and resolve paths as JSON\n"
        << "  scene inspect     Inspect RE3 SCN.20 scene tables and RSZ v16 as JSON\n"
        << "  user inspect      Read a standalone RE3 USER.2 / RSZ v16 structure\n"
        << "  user export       Export a verified RE3 rank copy or one reversible scalar edit\n"
        << "  schema inspect    Inspect RSZ JSON metadata\n"
        << "  schema profiles   List supported schema profiles\n\n"

        << "Options:\n"
        << "  --help                Display this help message\n"
        << "  --version             Display REClone version\n"
        << "  --strict              Reject unknown field tokens\n"
        << "  --research            Allow legacy headers and shared names in REasy\n"
        << "  --format <format>     Select re-rsz (default) or reasy\n"
        << "  --profile <name>      Select a schema source profile\n"
        << "  --resolution-details  Display field resolution diagnostics\n\n"

        << "Examples:\n"
        << "  reclone schema profiles\n"
        << "  reclone schema inspect rszre2.json\n"
        << "  reclone schema inspect rszre2.json"
        << " --strict\n"
        << "  reclone schema inspect rszre2.json"
        << " --profile re2-legacy-re-rsz-56f45a8\n"
        << "  reclone schema inspect rszre2.json"
        << " --profile re2-legacy-re-rsz-56f45a8"
        << " --resolution-details\n\n"

        << "Profile selection does not verify input provenance.\n"
        << "Candidate corrections are not verified binary layouts.\n";
}


std::optional<SchemaProfile> parse_profile(
    std::string_view name
)
{
    if (name == "unspecified")
    {
        return SchemaProfile::Unspecified;
    }

    for (const auto profile : supported_profiles)
    {
        const auto info =
            get_schema_profile_info(profile);

        if (
            info.has_value() &&
            info->name == name
        )
        {
            return profile;
        }
    }

    return std::nullopt;
}


void print_profile_info(
    const SchemaProfileInfo& info
)
{
    std::cout
        << "Profile: " << info.name << '\n'
        << "  Game: " << info.game << '\n'
        << "  Variant: " << info.variant << '\n'
        << "  Source: " << info.source << '\n'
        << "  Filename: " << info.filename << '\n'
        << "  Expected revision: "
        << info.revision << '\n'
        << "  Expected SHA-256: "
        << info.sha256 << '\n';
}


void print_profiles()
{
    print_version();

    std::cout
        << "\nSupported RSZ Schema Profiles\n"
        << "========================================\n\n"

        << "Profile: unspecified\n"
        << "  Description: Generic metadata interpretation\n"
        << "  Profile-specific corrections: Disabled\n\n";

    for (const auto profile : supported_profiles)
    {
        const auto info =
            get_schema_profile_info(profile);

        if (info.has_value())
        {
            print_profile_info(*info);
            std::cout << '\n';
        }
    }

    std::cout
        << "Profiles must be selected explicitly.\n"
        << "Expected provenance does not prove file identity.\n";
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


std::string_view resolution_status_name(
    FieldTypeResolutionStatus status
)
{
    switch (status)
    {
        case FieldTypeResolutionStatus::Unresolved:
            return "Unresolved";

        case FieldTypeResolutionStatus::ReportedOnly:
            return "ReportedOnly";

        case FieldTypeResolutionStatus::CandidateCorrection:
            return "CandidateCorrection";

        case FieldTypeResolutionStatus::ConflictingMetadata:
            return "ConflictingMetadata";

        case FieldTypeResolutionStatus::OpaqueData:
            return "OpaqueData";
    }

    return "UnknownResolutionStatus";
}


std::string_view field_kind_name(
    FieldKind kind
)
{
    switch (kind)
    {
        case FieldKind::Unknown:
            return "Unknown";

        case FieldKind::Boolean:
            return "Boolean";

        case FieldKind::S8:
            return "S8";

        case FieldKind::S16:
            return "S16";

        case FieldKind::S32:
            return "S32";

        case FieldKind::S64:
            return "S64";

        case FieldKind::U8:
            return "U8";

        case FieldKind::U16:
            return "U16";

        case FieldKind::U32:
            return "U32";

        case FieldKind::U64:
            return "U64";

        case FieldKind::F16:
            return "F16";

        case FieldKind::F32:
            return "F32";

        case FieldKind::F64:
            return "F64";

        case FieldKind::String:
            return "String";

        case FieldKind::Guid:
            return "Guid";

        case FieldKind::ObjectReference:
            return "ObjectReference";

        case FieldKind::UserData:
            return "UserData";

        case FieldKind::GameObjectReference:
            return "GameObjectReference";

        case FieldKind::Resource:
            return "Resource";

        case FieldKind::Uri:
            return "Uri";

        case FieldKind::Float2:
            return "Float2";

        case FieldKind::Float3:
            return "Float3";

        case FieldKind::Float4:
            return "Float4";

        case FieldKind::Int2:
            return "Int2";

        case FieldKind::Int3:
            return "Int3";

        case FieldKind::Int4:
            return "Int4";

        case FieldKind::Uint2:
            return "Uint2";

        case FieldKind::Uint3:
            return "Uint3";

        case FieldKind::Vec2:
            return "Vec2";

        case FieldKind::Vec3:
            return "Vec3";

        case FieldKind::Vec4:
            return "Vec4";

        case FieldKind::Half4:
            return "Half4";

        case FieldKind::Mat4:
            return "Mat4";

        case FieldKind::Quaternion:
            return "Quaternion";

        case FieldKind::Aabb:
            return "Aabb";

        case FieldKind::Capsule:
            return "Capsule";

        case FieldKind::Color:
            return "Color";

        case FieldKind::Cylinder:
            return "Cylinder";

        case FieldKind::Frustum:
            return "Frustum";

        case FieldKind::KeyFrame:
            return "KeyFrame";

        case FieldKind::Obb:
            return "Obb";

        case FieldKind::Plane:
            return "Plane";

        case FieldKind::Point:
            return "Point";

        case FieldKind::Position:
            return "Position";

        case FieldKind::Range:
            return "Range";

        case FieldKind::RangeI:
            return "RangeI";

        case FieldKind::Rect:
            return "Rect";

        case FieldKind::RuntimeType:
            return "RuntimeType";

        case FieldKind::Size:
            return "Size";

        case FieldKind::Sphere:
            return "Sphere";

        case FieldKind::Struct:
            return "Struct";

        case FieldKind::Triangle:
            return "Triangle";

        case FieldKind::Data:
            return "Data";

        case FieldKind::DateTime:
            return "DateTime";

        case FieldKind::C8:
            return "C8";

        case FieldKind::Line:
            return "Line";

        case FieldKind::LineSegment:
            return "LineSegment";

        case FieldKind::PlaneXZ:
            return "PlaneXZ";

        case FieldKind::Segment:
            return "Segment";

        case FieldKind::Enum:
            return "Enum";

        case FieldKind::Area:
            return "Area";

        case FieldKind::Cone:
            return "Cone";
    }

    return "UnknownFieldKind";
}


// Print a numeric RSZ type identifier without
// leaving hexadecimal formatting active.

void print_class_type_id(
    std::uint32_t type_id
)
{
    std::cout
        << "0x"
        << std::uppercase
        << std::hex
        << std::setw(8)
        << std::setfill('0')
        << type_id
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}


// Preserve the existing unknown field report.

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
            << diagnostic_index << '\n'
            << "  Class type ID: ";

        print_class_type_id(
            field.class_type_id
        );

        std::cout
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


void print_resolution_statistics(
    const SchemaLoadStatistics& statistics
)
{
    const auto& counts =
        statistics.resolution;

    std::cout
        << "\nRSZ Field Resolution Statistics\n"
        << "========================================\n"

        << "Reported-only fields: "
        << counts.reported_only_count
        << '\n'

        << "Candidate corrections: "
        << counts.candidate_correction_count
        << '\n'

        << "Conflicting metadata: "
        << counts.conflicting_metadata_count
        << '\n'

        << "Opaque Data fields: "
        << counts.opaque_data_count
        << '\n'

        << "Unresolved fields: "
        << counts.unresolved_count
        << '\n'

        << "Total classified fields: "
        << counts.total_count()
        << '\n'

        << "Fields requiring semantic research: "
        << counts.requires_type_research_count()
        << '\n'

        << "Resolution diagnostic entries: "
        << statistics.resolution_diagnostics.size()
        << "\n\n"

        << "Metadata recognition does not verify binary layouts.\n"
        << "Candidate corrections are provisional.\n\n";
}


// Resolve diagnostic references through the registry.
//
// Original metadata is obtained directly from the
// registered class and field definitions.

void print_resolution_diagnostics(
    const SchemaRegistry& registry,
    const SchemaLoadStatistics& statistics
)
{
    if (
        statistics.resolution_diagnostics.empty()
    )
    {
        return;
    }

    std::cout
        << "\nRSZ Field Resolution Diagnostics\n"
        << "========================================\n"
        << "Resolution entries: "
        << statistics.resolution_diagnostics.size()
        << "\n\n";

    std::size_t diagnostic_index = 0;

    for (
        const auto& diagnostic :
        statistics.resolution_diagnostics
    )
    {
        ++diagnostic_index;

        std::cout
            << "Resolution entry #"
            << diagnostic_index
            << '\n'

            << "  Class type ID: ";

        print_class_type_id(
            diagnostic.class_type_id
        );

        std::cout
            << '\n'
            << "  Field index: "
            << diagnostic.field_index
            << '\n';

        const auto* definition =
            registry.find_by_id(
                diagnostic.class_type_id
            );

        if (
            definition == nullptr ||
            diagnostic.field_index >=
                definition->fields.size()
        )
        {
            std::cout
                << "  Metadata unavailable\n"
                << "----------------------------------------\n";

            continue;
        }

        const auto& field =
            definition->fields[
                diagnostic.field_index
            ];

        const auto& resolution =
            diagnostic.resolution;

        std::cout
            << "  Class name: "
            << std::quoted(definition->name)
            << '\n'

            << "  Field name: "
            << std::quoted(field.name)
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

            << "  Resolution status: "
            << resolution_status_name(
                resolution.status
            )
            << '\n'

            << "  Reported kind: "
            << field_kind_name(
                resolution.reported_kind
            )
            << '\n'

            << "  Candidate kind: ";

        if (
            resolution.candidate_kind.has_value()
        )
        {
            std::cout
                << field_kind_name(
                    *resolution.candidate_kind
                );
        }
        else
        {
            std::cout << "None";
        }

        std::cout
            << '\n'
            << "  Binary layout verified: No\n"
            << "----------------------------------------\n";
    }

    std::cout << '\n';
}


int inspect_schema(
    const std::filesystem::path& path,
    const SchemaLoadOptions& options,
    bool resolution_details
)
{
    const SchemaLoader loader;

    print_version();

    std::cout
        << "\nRSZ Schema Inspector\n"
        << "------------------------------\n"
        << "File: " << path << '\n'

        << "Strict mode: "
        << (
            options.reject_unknown_field_types
                ? "Enabled"
                : "Disabled"
        )
        << '\n';

    const auto profile_info =
        get_schema_profile_info(
            options.profile
        );

    if (profile_info.has_value())
    {
        print_profile_info(
            *profile_info
        );

        std::cout
            << "Input provenance verified: No\n";
    }
    else
    {
        std::cout
            << "Profile: unspecified\n"
            << "Profile-specific corrections: Disabled\n";
    }

    std::cout << '\n';

    const auto result =
        loader.load_file(
            path,
            options
        );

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

    const auto& statistics =
        result.statistics;

    const auto& registry =
        *result.registry;

    std::cout
        << "Status: Success\n"

        << "Schema format: "
        << (result.format == SchemaFormat::Reasy ? "reasy" : "re-rsz")
        << '\n'
        << "Declared parent links: " << statistics.parents.declared << '\n'
        << "Missing parent targets: " << statistics.parents.missing << '\n'

        << "Ambiguous parent targets: " << statistics.parents.ambiguous << '\n'
        << "Ambiguous class names: " << registry.ambiguous_name_count() << '\n'
        << "REasy comment header: " << (result.reasy_comment ? "yes" : "no") << '\n'
        << "Registered classes: "
        << registry.size()
        << '\n'

        << "Repeated field occurrences: " << statistics.repeated_field_names.size() << '\n'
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

    print_resolution_statistics(
        statistics
    );

    if (resolution_details)
    {
        for (const auto& repeat : statistics.repeated_field_names)
        {
            const auto& cls = *registry.find_by_id(repeat.class_type_id);
            std::cout << "Repeated name in " << std::quoted(cls.name) << " (0x"
                      << std::hex << cls.type_id << std::dec << "): "
                      << std::quoted(cls.fields[repeat.first].name)
                      << " at ordinals " << repeat.first << " and " << repeat.repeated << '\n';
        }
        print_resolution_diagnostics(
            registry,
            statistics
        );
    }

    std::cout
        << "Schema metadata successfully loaded.\n";

    return EXIT_SUCCESS_CODE;
}


int handle_schema_command(
    int argc,
    char* argv[]
)
{
    if (argc < 3)
    {
        print_schema_usage(
            std::cerr
        );

        return EXIT_USAGE_CODE;
    }

    const std::string_view subcommand =
        argv[2];

    if (subcommand == "profiles")
    {
        if (argc != 3)
        {
            print_schema_usage(
                std::cerr
            );

            return EXIT_USAGE_CODE;
        }

        print_profiles();

        return EXIT_SUCCESS_CODE;
    }

    if (
        subcommand != "inspect" ||
        argc < 4
    )
    {
        print_schema_usage(
            std::cerr
        );

        return EXIT_USAGE_CODE;
    }

    SchemaLoadOptions options;

    bool profile_selected = false;
    bool format_selected = false;

    bool resolution_details = false;

    for (int i = 4; i < argc; ++i)
    {
        const std::string_view option =
            argv[i];

        if (option == "--strict")
        {
            if (
                options.reject_unknown_field_types
            )
            {
                std::cerr
                    << "Duplicate option: --strict\n";

                return EXIT_USAGE_CODE;
            }

            options.reject_unknown_field_types =
                true;
        }
        else if (
            option == "--resolution-details"
        )
        {
            if (resolution_details)
            {
                std::cerr
                    << "Duplicate option: "
                    << "--resolution-details\n";

                return EXIT_USAGE_CODE;
            }

            resolution_details = true;
        }
        else if (option == "--research")
        {
            if (options.reasy_research)
            {
                std::cerr << "Duplicate option: --research\n";
                return EXIT_USAGE_CODE;
            }
            options.reasy_research = true;
        }
        else if (option == "--format")
        {
            if (format_selected)
            {
                std::cerr << "Duplicate option: --format\n";
                return EXIT_USAGE_CODE;
            }
            if (++i == argc || std::string_view(argv[i]).starts_with("--"))
            {
                std::cerr << "Missing format after --format\n";
                return EXIT_USAGE_CODE;
            }

            const std::string_view format = argv[i];
            if (format == "reasy")
            {
                options.format = SchemaFormat::Reasy;
            }
            else if (format != "re-rsz")
            {
                std::cerr << "Unknown schema format: " << format << '\n';
                return EXIT_USAGE_CODE;
            }
            format_selected = true;
        }
        else if (option == "--profile")
        {
            if (profile_selected)
            {
                std::cerr
                    << "Duplicate option: --profile\n";

                return EXIT_USAGE_CODE;
            }

            if (
                i + 1 >= argc ||
                std::string_view(
                    argv[i + 1]
                ).starts_with("--")
            )
            {
                std::cerr
                    << "Missing profile name after --profile\n";

                return EXIT_USAGE_CODE;
            }

            const auto profile =
                parse_profile(
                    argv[++i]
                );

            if (!profile.has_value())
            {
                std::cerr
                    << "Unknown schema profile: "
                    << argv[i]
                    << '\n'
                    << "Use reclone schema profiles "
                    << "to list supported profiles.\n";

                return EXIT_USAGE_CODE;
            }

            options.profile =
                *profile;

            profile_selected = true;
        }
        else
        {
            std::cerr
                << "Unknown option: "
                << option
                << '\n';

            return EXIT_USAGE_CODE;
        }
    }

    if (options.reasy_research && options.format != SchemaFormat::Reasy)
    {
        std::cerr << "--research requires --format reasy.\n";
        return EXIT_USAGE_CODE;
    }
    if (options.format == SchemaFormat::Reasy &&
        options.profile != SchemaProfile::Unspecified)
    {
        std::cerr << "REasy requires the unspecified profile.\n";
        return EXIT_USAGE_CODE;
    }

    return inspect_schema(
        std::filesystem::path(argv[3]),
        options,
        resolution_details
    );
}

} // namespace


int main(
    int argc,
    char* argv[]
)
{
    try
    {
        if (argc == 1)
        {
            print_help();

            return EXIT_SUCCESS_CODE;
        }

        const std::string_view command =
            argv[1];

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

        if (command == "cfil") return reclone::cli::handle_cfil(argc, argv);
        if (command == "tex") return reclone::cli::handle_tex(argc, argv);
        if (command == "asset")
        {
            return reclone::cli::handle_asset_command(argc, argv);
        }

        if (command == "metadata")
        {
            return reclone::cli::handle_metadata_command(argc, argv);
        }

        if (command == "reference")
        {
            return reclone::cli::handle_reference_command(argc, argv);
        }

        if (command == "resource")
        {
            return reclone::cli::handle_resource_command(argc, argv);
        }

        if (command == "scene")
        {
            return reclone::cli::handle_scene_command(argc, argv);
        }

        if (command == "user")
        {
            return reclone::cli::handle_user_command(argc, argv);
        }

        if (command == "schema")
        {
            return handle_schema_command(
                argc,
                argv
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
