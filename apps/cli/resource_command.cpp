#include "scene_inspector.hpp"
#include "offline_data.hpp"
#include "resource_command.hpp"
#include "sha256.hpp"
#include "staged_output.hpp"
#include "user_inspector.hpp"
#include "user_io.hpp"

#include "reclone/resource/catalog.hpp"
#include "reclone/resource/dependencies.hpp"
#include "reclone/resource/path.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reclone::cli
{
namespace
{
using namespace resource;
using Json = nlohmann::json;
using user_io::hex;
using Path = std::filesystem::path;

struct Request
{
    std::string action;
    std::string path;
    std::vector<Mount> mounts;
    Options options;
    bool scene = false;
    bool fields = false;
    bool bundled = false;
    bool bundled_names = false;
    std::optional<Path> rank;
    std::optional<Path> output;
    std::optional<std::string> expected;
    std::optional<std::size_t> offset;
    std::optional<std::size_t> limit;
};

[[noreturn]] void usage()
{
    throw std::invalid_argument(
        "Usage: reclone resource list | inspect <path> | extract <path> | deps <path>\n"
        "  --profile re3-legacy --stm <natives/stm> or --pak <file> (repeatable)\n"
        "  [--names <list> | --bundled-names] [--prefer-last] [--max-bytes <n>] [--json]\n"
        "  list: [--offset <n>] [--limit <1..1000>]\n"
        "  inspect: [--scene [--bundled] [--fields]] [--rank-fields <reasy-json>] [--expect-sha256 <digest>]\n"
        "  extract: --output <new-file> [--expect-sha256 <digest>]");
}

std::size_t number(std::string_view text)
{
    std::size_t value{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end)
    {
        usage();
    }
    return value;
}

Request parse(int argc, char* argv[])
{
    int cursor = 2;
    auto take = [&]() -> std::string_view {
        if (cursor >= argc || !argv[cursor][0] || std::string_view(argv[cursor]).starts_with("--"))
        {
            usage();
        }
        return argv[cursor++];
    };
    Request r;
    r.action = take();
    if (r.action != "list")
    {
        if (r.action != "inspect" && r.action != "extract" && r.action != "deps")
        {
            usage();
        }
        r.path = normalize_path(take());
    }
    bool profile = false;
    bool json = false;
    bool bounded = false;
    while (cursor < argc)
    {
        const std::string_view key = argv[cursor++];
        if (key == "--profile" && !profile && take() == "re3-legacy")
        {
            profile = true;
        }
        else if (key == "--stm" || key == "--pak")
        {
            r.mounts.push_back({key == "--stm" ? Source::Stm : Source::Pak, Path(take())});
        }
        else if (key == "--bundled-names" && !r.bundled_names && !r.options.names)
        {
            r.bundled_names = true;
        }
        else if (key == "--fields" && !r.fields)
        {
            r.fields = true;
        }
        else if (key == "--bundled" && !r.bundled)
        {
            r.bundled = true;
        }
        else if (key == "--names" && !r.options.names && !r.bundled_names)
        {
            r.options.names = take();
        }
        else if (key == "--json" && !json)
        {
            json = true;
        }
        else if (key == "--prefer-last" && !r.options.prefer_last)
        {
            r.options.prefer_last = true;
        }
        else if (key == "--max-bytes" && !bounded)
        {
            r.options.max_bytes = number(take());
            bounded = true;
        }
        else if (key == "--offset" && !r.offset && r.action == "list")
        {
            r.offset = number(take());
        }
        else if (key == "--limit" && !r.limit && r.action == "list")
        {
            r.limit = number(take());
            if (!*r.limit || *r.limit > 1000)
            {
                usage();
            }
        }
        else if (key == "--scene" && !r.scene && r.action == "inspect" &&
                 r.path.ends_with(".scn.20"))
        {
            r.scene = true;
        }
        else if (key == "--rank-fields" && !r.rank && r.action == "inspect" &&
                 r.path.ends_with(".user.2"))
        {
            r.rank = take();
        }
        else if (key == "--output" && !r.output && r.action == "extract")
        {
            r.output = take();
        }
        else if (key == "--expect-sha256" && !r.expected &&
                 (r.action == "inspect" || r.action == "extract"))
        {
            r.expected = take();
            if (r.expected->size() != 64)
            {
                usage();
            }
            for (auto& c : *r.expected)
            {
                if (c >= 'A' && c <= 'F')
                {
                    c = static_cast<char>(c - 'A' + 'a');
                }
                if (!(c >= 'a' && c <= 'f') && !(c >= '0' && c <= '9'))
                {
                    usage();
                }
            }
        }
        else
        {
            usage();
        }
    }
    if (!profile || ((r.bundled || r.fields) && !r.scene) || r.mounts.empty() || r.mounts.size() > 32 ||
        !r.options.max_bytes || r.options.max_bytes > (256u << 20) ||
        (r.action == "extract" && !r.output))
    {
        usage();
    }
    if (r.action == "extract")
    {
        r.options.cache_bytes = 0; // read back from the source at publication
    }
    return r;
}

Json entry_info(const Catalog& catalog, std::size_t id)
{
    const auto& e = catalog.entries()[id];
    Json row = {
        {"id", id}, {"mount", e.mount}, {"hash", hex(e.hash, 16)},
        {"stored_size", e.stored_size}, {"size", e.size},
        {"codec", e.codec == Codec::Stored ? "stored" :
                  e.codec == Codec::Deflate ? "deflate" : "zstd"}
    };
    if (e.spelling.empty())
    {
        row["offset"] = e.offset;
        row["checksum_word"] = hex(e.checksum, 16);
        row["name_candidates"] = catalog.names(e.hash);
        row["name_evidence"] = catalog.names(e.hash).empty() ? "hash-only" : "list-candidate";
        if (catalog.names(e.hash).size() == 1)
        {
            row["profile_suffix"] = re3_suffix(catalog.names(e.hash).front());
        }
    }
    else
    {
        row["name_evidence"] = "loose-file";
        row["spelling"] = e.spelling;
        row["profile_suffix"] = re3_suffix("natives/stm/" + e.spelling);
        row["key"] = normalize_path("natives/stm/" + e.spelling);
    }
    return row;
}

Json describe(const Match& match)
{
    Json out = {{"status", match.status}, {"candidates", match.candidates},
                {"selected", match.selected ? Json(*match.selected) : Json(nullptr)}};
    if (!match.key.empty())
    {
        out["key"] = match.key;
        out["profile_suffix"] = re3_suffix(match.key);
        out["hash"] = hex(match.hash, 16);
    }
    return out;
}

void list(Json& out, const Catalog& catalog, const Request& r)
{
    const auto count = catalog.entries().size();
    const auto start = std::min(count, r.offset.value_or(0));
    const auto end = std::min(count, start + r.limit.value_or(200));
    auto rows = Json::array();
    for (auto i = start; i < end; ++i)
    {
        rows.push_back(entry_info(catalog, i));
    }
    out["offset"] = start;
    out["next_offset"] = end == count ? Json(nullptr) : Json(end);
    out["entries"] = std::move(rows);
}

int dependencies(Json& out, Catalog& catalog, const Request& request)
{
    const auto graph = trace_user_dependencies(catalog, request.path);
    out["scope"] = "user-table-paths";
    out["users"] = graph.users;
    out["decoded_bytes"] = graph.decoded_bytes;
    out["unresolved"] = graph.unresolved;
    auto rows = Json::array();
    for (const auto& e : graph.edges)
    {
        Json row = {{"source", e.source}, {"table", e.table}, {"ordinal", e.ordinal},
                    {"record_offset", e.record_offset}, {"traversal", e.traversal},
                    {"target", describe(e.target)}};
        row["string_offset"] = e.string_offset ? Json(*e.string_offset) : Json(nullptr);
        if (e.instance)
        {
            row["instance"] = *e.instance;
        }
        if (e.target.status == "unsupported-encoding")
        {
            row["utf16_units"] = std::vector<std::uint16_t>(e.original.begin(), e.original.end());
        }
        else
        {
            row["path"] = e.path;
        }
        rows.push_back(std::move(row));
    }
    out["edges"] = std::move(rows);
    return graph.unresolved ? 3 : 0;
}

int run(Json& out, const Request& request)
{
    Catalog catalog(request.mounts, request.options,
                    request.bundled_names ? bundled_re3_names() : std::string{});
    out = {{"report_version", 1}, {"action", request.action}, {"profile", "re3-legacy"},
           {"entry_count", catalog.entries().size()}, {"duplicate_names", catalog.duplicate_names()},
           {"unmatched_names", catalog.unmatched_names()}, {"prefer_last", request.options.prefer_last}};
    if (request.bundled_names)
    {
        out["name_source"] = "bundled-re3";
    }
    out["mounts"] = Json::array();
    for (std::size_t i = 0; i < request.mounts.size(); ++i)
    {
        Json mount = {{"id", i}, {"source", "stm"}};
        if (request.mounts[i].source == Source::Pak)
        {
            mount["source"] = "pak";
            mount["version"] = "4.0";
            mount["fingerprint"] = hex(catalog.fingerprint(i), 8);
        }
        out["mounts"].push_back(std::move(mount));
    }
    if (request.action == "list")
    {
        list(out, catalog, request);
        return 0;
    }
    const auto match = catalog.resolve(request.path);
    out["match"] = describe(match);
    if (!match.selected)
    {
        return 3;
    }
    const auto id = *match.selected;
    out["entry"] = entry_info(catalog, id);
    if (request.action == "deps")
    {
        return dependencies(out, catalog, request);
    }
    const auto bytes = catalog.read(id);
    const auto digest = sha256(*bytes);
    if (request.expected && *request.expected != digest)
    {
        throw std::runtime_error("Decoded resource SHA-256 mismatch.");
    }
    out["sha256"] = digest;
    out["digest_checked"] = request.expected.has_value();
    if (request.output)
    {
        if (catalog.contains_output(*request.output))
        {
            throw std::runtime_error("Extraction inside an STM mount is disabled.");
        }
        publish_verified(*request.output, *bytes, [&](const Path& staged) {
            if (user_io::read_file(staged, request.options.max_bytes) != *bytes ||
                *catalog.read(id) != *bytes)
            {
                throw std::runtime_error("Extraction verification failed.");
            }
        });
    }
    else if (request.scene)
    {
        auto inspection = inspect_scene_bytes(*bytes, std::nullopt, request.bundled, request.fields);
        if (inspection.contains("error"))
        {
            std::cerr << inspection.dump() << '\n';
            return 1;
        }
        out["inspection"] = std::move(inspection);
        if ((request.bundled || request.fields) &&
            out.at("inspection").at("catalog").at("status") != "non-rt-candidate")
        {
            return 3;
        }
    }
    else if (match.key.ends_with(".user.2"))
    {
        out["inspection"] = inspect_user_bytes(*bytes, std::nullopt, request.rank);
    }
    return 0;
}
} // namespace

int handle_resource_command(int argc, char* argv[])
{
    Request request;
    try
    {
        request = parse(argc, argv);
    }
    catch (const std::invalid_argument& error)
    {
        std::cerr << error.what() << '\n';
        return 2;
    }
    Json report;
    const auto code = run(report, request);
    if (code == 1) { return code; }
    std::cout << report.dump(2) << '\n';
    return code;
}
} // namespace reclone::cli
