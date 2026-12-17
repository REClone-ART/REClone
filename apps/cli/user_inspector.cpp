#include "user_inspector.hpp"
#include "sha256.hpp"

#include "reclone/rsz/schema/schema_loader.hpp"
#include "reclone/user/re3_user_reader.hpp"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;
using user::Re3UserDocument;
using user::Re3UserReader;
using rsz::schema::SchemaFormat;
using Path = std::filesystem::path;

struct Pin
{
    SchemaFormat format;
    std::string_view variant;
    std::string_view relative_path;
    std::string_view revision;
    std::string_view digest;
};

constexpr Pin pins[] = {
#include "re3_pins.inc"
};

std::vector<std::uint8_t> read_file(const Path& path, std::size_t limit)
{
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream)
    {
        throw std::runtime_error("Cannot open input file.");
    }
    const std::streamoff size = stream.tellg();
    if (size < 0 || static_cast<std::uint64_t>(size) > limit)
    {
        throw std::runtime_error("Invalid file length or file exceeds inspection budget.");
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    stream.seekg(0);
    if (size > 0)
    {
        stream.read(reinterpret_cast<char*>(bytes.data()), size);
    }
    if (!stream || stream.peek() != std::char_traits<char>::eof() || stream.bad())
    {
        throw std::runtime_error("Input size changed or read failed.");
    }
    return bytes;
}

std::string hex(std::uint64_t value, int width = 0)
{
    std::ostringstream stream;
    stream << "0x" << std::hex << std::setfill('0') << std::setw(width) << value;
    return stream.str();
}

// Compare every non-null record to ONE verified snapshot. Keep the same
// buffer for both hash and parse, and release the registry before the next.
Json compare_pin(const Re3UserDocument& doc, const Path& catalog, const Pin& pin)
{
    const auto bytes = read_file(catalog / pin.relative_path, 128u * 1024u * 1024u);
    if (sha256(bytes) != pin.digest)
    {
        throw std::runtime_error("SHA-256 mismatch.");
    }
    rsz::schema::SchemaLoadOptions options;
    options.format = pin.format;
    const auto loaded = rsz::schema::SchemaLoader{}.load(
        {reinterpret_cast<const char*>(bytes.data()), bytes.size()}, options
    );
    if (!loaded.succeeded())
    {
        throw std::runtime_error(loaded.error_message);
    }

    std::size_t missing = 0;
    std::size_t mismatched = 0;
    std::size_t matched = 0;
    Json first_conflict = nullptr;
    for (std::size_t i = 1; i < doc.rsz.instances.size(); ++i)
    {
        const auto& row = doc.rsz.instances[i];
        const auto* definition = loaded.registry->find_by_id(*row.type_id);
        if (!definition)
        {
            ++missing;
        }
        else if (definition->crc != *row.crc)
        {
            ++mismatched;
        }
        else
        {
            ++matched;
            continue;
        }
        if (first_conflict.is_null())
        {
            first_conflict = {{"index", i}, {"reason", definition ? "crc" : "missing-type"}};
            if (definition)
            {
                first_conflict["expected_crc"] = hex(definition->crc, 8);
            }
        }
    }

    const bool candidate = matched > 0 && missing == 0 && mismatched == 0;
    return {
        {"source", pin.format == SchemaFormat::Reasy ? "REasy" : "RE_RSZ"},
        {"variant", pin.variant}, {"revision", pin.revision}, {"sha256", pin.digest},
        {"matched", matched}, {"missing_types", missing}, {"crc_mismatches", mismatched},
        {"first_conflict", first_conflict}, {"candidate", candidate}
    };
}

Json compare_catalog(const Re3UserDocument& doc, const std::optional<Path>& catalog)
{
    Json results = Json::array();
    if (!catalog)
    {
        return {{"status", "unchecked"}, {"snapshots", results}};
    }
    bool legacy = false;
    bool rt = false;
    for (const auto& pin : pins)
    {
        try
        {
            auto result = compare_pin(doc, *catalog, pin);
            if (result.at("candidate").get<bool>())
            {
                (pin.variant == "re3-legacy" ? legacy : rt) = true;
            }
            results.push_back(std::move(result));
        }
        catch (const std::exception& e)
        {
            throw std::runtime_error("Catalog " + std::string(pin.relative_path) + " - " + e.what());
        }
    }
    const char* status = "unmatched-or-mixed";
    if (doc.rsz.instances.size() <= 1)
    {
        status = "no-evidence";
    }
    else if (legacy)
    {
        status = rt ? "ambiguous" : "non-rt-candidate";
    }
    else if (rt)
    {
        status = "rt-only";
    }
    return {{"status", status}, {"snapshots", std::move(results)}};
}

Json make_report(const Re3UserDocument& doc, const std::string& digest, Json comparison)
{
    const auto base = doc.rsz_offset();
    const auto& header = doc.rsz.header;
    const auto location = [base](std::uint64_t offset) -> Json {
        return {{"relative", offset}, {"absolute", base + offset}};
    };
    const auto table = [](user::UserTable row) -> Json {
        return {{"count", row.count}, {"offset", row.file_offset}};
    };
    Json sections = {
        {"objects", location(*header.object_table_offset)},
        {"instances", location(*header.instance_info_offset)},
        {"userdata", *header.userdata_info_offset ? location(*header.userdata_info_offset) : Json(nullptr)},
        {"payload", location(*header.data_offset)}
    };

    Json instances = Json::array();
    for (std::size_t index = 0; index < doc.rsz.instances.size(); ++index)
    {
        const auto& row = doc.rsz.instances[index];
        instances.push_back({
            {"index", index}, {"type_id", hex(*row.type_id, 8)}, {"crc", hex(*row.crc, 8)},
            {"offset", location(*header.instance_info_offset + 8ull * index)}
        });
    }
    Json report = {
        {"report_version", 1}, {"scope", "structure-only"}, {"profile", "re3-legacy"},
        {"file_size", base + doc.rsz_size()}, {"sha256", digest},
        {"user", {
            {"magic", "USR"}, {"selected_version", 2}, {"reserved", hex(doc.reserved, 16)},
            {"resources", table(doc.resources)}, {"userdata", table(doc.userdata)},
            {"info_count", doc.info_count}
        }},
        {"rsz", {
            {"version", header.version}, {"file_offset", base}, {"size", doc.rsz_size()},
            {"flags", hex(*header.flags, 8)}, {"sections", std::move(sections)},
            {"object_count", header.object_count}, {"objects", doc.rsz.object_table},
            {"instance_count", header.instance_count}, {"userdata_count", *header.userdata_count},
            {"payload_size", doc.rsz.data.size()}, {"fields_decoded", false}
        }}
    };
    report["rsz"]["instances"] = std::move(instances);
    report["catalog"] = std::move(comparison);
    return report;
}

void print_text(const Json& report)
{
    const auto& user = report.at("user");
    const auto& rsz = report.at("rsz");
    const auto& catalog = report.at("catalog");
    std::cout << "Selected profile: re3-legacy / USER.2\n"
              << "Bytes: " << report.at("file_size") << "\nSHA-256: "
              << report.at("sha256").get<std::string>() << '\n';
    for (const auto* key : {"resources", "userdata"})
    {
        const auto& table = user.at(key);
        std::cout << "USER " << key << ": " << table.at("count")
                  << " records, file offset " << hex(table.at("offset")) << '\n';
    }
    std::cout << "RSZ v" << rsz.at("version") << " at file offset " << hex(rsz.at("file_offset"))
              << ", " << rsz.at("size") << " bytes\n";
    for (const auto* key : {"objects", "instances", "userdata", "payload"})
    {
        const auto& section = rsz.at("sections").at(key);
        std::cout << "  " << key;
        if (section.is_null())
        {
            std::cout << " (absent)\n";
        }
        else
        {
            std::cout << "  RSZ+" << hex(section.at("relative"))
                      << "  file " << hex(section.at("absolute")) << '\n';
        }
    }
    std::cout << "Object indices: " << rsz.at("objects") << "\n"
              << "Instances: " << rsz.at("instance_count")
              << "  RSZ UserData rows: " << rsz.at("userdata_count") << '\n'
              << "Index  File offset  Type ID     CRC\n";
    for (const auto& instance : rsz.at("instances"))
    {
        std::cout << instance.at("index") << "  " << hex(instance.at("offset").at("absolute"))
                  << "  " << instance.at("type_id").get<std::string>()
                  << "  " << instance.at("crc").get<std::string>() << '\n';
    }
    std::cout << "Opaque payload: " << rsz.at("payload_size") << " bytes\n";
    for (const auto& pin : catalog.at("snapshots"))
    {
        std::cout << pin.at("source").get<std::string>() << " "
                  << pin.at("variant").get<std::string>() << "  matched " << pin.at("matched")
                  << ", missing " << pin.at("missing_types")
                  << ", CRC differences " << pin.at("crc_mismatches") << '\n';
    }
    std::cout << "Metadata: " << catalog.at("status").get<std::string>() << '\n'
              << "Structure only. Field completeness and game build are unverified.\n";
}

int usage()
{
    std::cerr << "Usage: reclone user inspect <file> --profile re3-legacy"
              << " [--catalog <validation-dir>] [--json]\n";
    return 2;
}
} // namespace

int handle_user_command(int argc, char* argv[])
{
    if (argc < 6 || std::string_view(argv[2]) != "inspect" ||
        std::string_view(argv[3]).starts_with("--"))
    {
        return usage();
    }
    bool profile = false;
    bool json = false;
    std::optional<Path> catalog;
    for (int i = 4; i < argc; ++i)
    {
        const std::string_view option = argv[i];
        if (option == "--profile" && !profile && i + 1 < argc &&
            std::string_view(argv[i + 1]) == "re3-legacy")
        {
            ++i;
            profile = true;
        }
        else if (option == "--catalog" && !catalog && i + 1 < argc &&
                 !std::string_view(argv[i + 1]).starts_with("--") && argv[i + 1][0])
        {
            catalog = Path(argv[++i]);
        }
        else if (option == "--json" && !json)
        {
            json = true;
        }
        else
        {
            return usage();
        }
    }
    if (!profile)
    {
        return usage();
    }

    const auto bytes = read_file(argv[3], Re3UserReader::max_file_bytes);
    const auto parsed = Re3UserReader{}.read(bytes);
    if (!parsed.succeeded())
    {
        std::cerr << "USER inspection failed: " << parsed.error_message << '\n';
        return 1;
    }
    const auto& doc = *parsed.document;
    auto comparison = compare_catalog(doc, catalog);
    const bool accepted = !catalog || comparison.at("status") == "non-rt-candidate";
    const auto report = make_report(doc, sha256(bytes), std::move(comparison));
    if (json)
    {
        std::cout << report.dump(2) << '\n';
    }
    else
    {
        print_text(report);
    }
    return accepted ? 0 : 3;
}
} // namespace reclone::cli
