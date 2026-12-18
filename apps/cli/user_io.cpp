#include "user_io.hpp"
#include "sha256.hpp"

#include <nlohmann/json.hpp>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace reclone::cli::user_io
{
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

std::string hex(std::uint64_t value, int width)
{
    std::ostringstream stream;
    stream << "0x" << std::hex << std::setfill('0') << std::setw(width) << value;
    return stream.str();
}

// Authenticate the exact bytes used for parsing.
rsz::schema::SchemaRegistry load_pin(const Path& path, const Pin& pin)
{
    const auto bytes = read_file(path, 128u * 1024u * 1024u);
    if (sha256(bytes) != pin.digest)
    {
        throw std::runtime_error("SHA-256 mismatch.");
    }
    rsz::schema::SchemaLoadOptions options;
    options.format = pin.format;
    auto loaded = rsz::schema::SchemaLoader{}.load(
        {reinterpret_cast<const char*>(bytes.data()), bytes.size()}, options
    );
    if (!loaded.succeeded())
    {
        throw std::runtime_error(loaded.error_message);
    }

    return std::move(*loaded.registry);
}

using Json = nlohmann::json;

namespace
{
Json compare_pin(const rsz::RszDocument& doc, const Path& catalog, const Pin& pin,
                 std::vector<std::string>* legacy_labels, rsz::schema::SchemaRegistry* legacy_schema)
{
    auto registry = load_pin(catalog / pin.relative_path, pin);
    std::size_t missing = 0;
    std::size_t mismatched = 0;
    std::size_t matched = 0;
    Json first_conflict = nullptr;
    for (std::size_t i = 1; i < doc.instances.size(); ++i)
    {
        const auto& row = doc.instances[i];
        const auto* definition = registry.find_by_id(*row.type_id);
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
    if (candidate && !pin.alternate && pin.variant == "re3-legacy" &&
        pin.format == SchemaFormat::Reasy)
    {
        if (legacy_labels)
        {
            legacy_labels->resize(doc.instances.size());
            for (std::size_t i = 1; i < doc.instances.size(); ++i)
            {
                (*legacy_labels)[i] = registry.find_by_id(*doc.instances[i].type_id)->name;
            }
        }
        // Keep the exact authenticated registry so a decoder never reopens a
        // different file after checking the IDs and CRCs.
        if (legacy_schema) *legacy_schema = std::move(registry);
    }
    return {
        {"source", pin.format == SchemaFormat::Reasy ? "REasy" : "RE_RSZ"},
        {"variant", pin.variant}, {"revision", pin.revision}, {"sha256", pin.digest},
        {"matched", matched}, {"missing_types", missing}, {"crc_mismatches", mismatched},
        {"first_conflict", first_conflict}, {"candidate", candidate}
    };
}

} // namespace

Json compare_catalog(const rsz::RszDocument& doc, const std::optional<Path>& catalog,
                     std::vector<std::string>* legacy_labels, std::span<const Pin> snapshots,
                     rsz::schema::SchemaRegistry* legacy_schema)
{
    if (legacy_schema) legacy_schema->clear();
    if (legacy_labels)
    {
        legacy_labels->clear();
    }
    Json results = Json::array();
    if (!catalog)
    {
        return {{"status", "unchecked"}, {"snapshots", results}};
    }
    bool legacy = false;
    bool rt = false;
    for (const auto& pin : snapshots)
    {
        try
        {
            auto result = compare_pin(doc, *catalog, pin, legacy_labels, legacy_schema);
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
    if (doc.instances.size() <= 1)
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
    if (legacy_schema && rt) legacy_schema->clear();
    if (legacy_labels && rt)
    {
        legacy_labels->clear();
    }
    return {{"status", status}, {"snapshots", std::move(results)}};
}

const Pin& rank_pin()
{
    // Do not silently adopt new labels or ordering when a manifest advances.
    constexpr std::string_view validated =
        "7f4da94514619026e756a1a1313d5f24a0bf92def9d27a28ac5484ff1e402eb2";
    for (const auto& pin : pins)
    {
        if (pin.format == SchemaFormat::Reasy && pin.variant == "re3-legacy" &&
            pin.digest == validated)
        {
            return pin;
        }
    }
    throw std::runtime_error("RE3 rank layout requires revalidation for this manifest.");
}
} // namespace reclone::cli::user_io
