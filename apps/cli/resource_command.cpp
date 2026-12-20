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
#include "reclone/resource/format_versions.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <iostream>
#include <optional>
#include <set>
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
    std::string profile;
    std::string path;
    std::vector<Mount> mounts;
    Options options;
    bool scene = false;
    bool fields = false;
    bool graph = false;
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
        "Usage: reclone resource profiles | formats [--game <key>] | list | inspect <path> | extract <path> | deps <path>\n"
        "  --profile <id> --stm <dir> or --x64 <dir> or --pak <file> (repeatable)\n"
        "  [--names <list> | --bundled-names] [--prefer-last] [--max-bytes <n>] [--json]\n"
        "  deps: USER.2 or MOTBANK.3 with --profile re3-legacy\n"
        "  list: [--offset <n>] [--limit <1..1000>]\n"
        "  inspect: [--scene [--bundled] [--fields] [--graph]] [--rank-fields <reasy-json>] [--expect-sha256 <digest>]\n"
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
        r.path = take();
    }
    bool json = false;
    bool bounded = false;
    while (cursor < argc)
    {
        const std::string_view key = argv[cursor++];
        if (key == "--profile" && r.profile.empty())
        {
            r.profile = take();
        }
        else if (key == "--stm" || key == "--x64" || key == "--pak")
        {
            const auto source = key == "--pak" ? Source::Pak : key == "--stm" ? Source::Stm : Source::X64;
            r.mounts.push_back({source, Path(take())});
        }
        else if (key == "--bundled-names" && !r.bundled_names && !r.options.names)
        {
            r.bundled_names = true;
        }
        else if (key == "--graph" && !r.graph)
        {
            r.graph = true;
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
        else if (key == "--scene" && !r.scene && r.action == "inspect")
        {
            r.scene = true;
        }
        else if (key == "--rank-fields" && !r.rank && r.action == "inspect")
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
    const auto& profiles = ekey_catalog().at("profiles");
    if (!profiles.contains(r.profile)) usage();
    const bool x64 = profiles.at(r.profile).at("root") == "x64";
    r.options.root = x64 ? PathRoot::X64 : PathRoot::Stm;
    for (const auto& mount : r.mounts)
    {
        if (mount.source != Source::Pak && (mount.source == Source::X64) != x64) usage();
    }
    if (!r.path.empty()) r.path = normalize_path(r.path, r.options.root);
    if ((r.profile != "re3-legacy" && (r.action == "deps" || r.scene || r.rank)) ||
        (r.scene && !r.path.ends_with(".scn.20")) || (r.rank && !r.path.ends_with(".user.2")) ||
        ((r.bundled || r.fields || r.graph) && !r.scene) || r.mounts.empty() || r.mounts.size() > 32 ||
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

Json entry_info(const Catalog& catalog, std::size_t id, const Request& r)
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
        row["attributes"] = hex(e.attributes, 16);
        row["checksum_word"] = hex(e.checksum, 16);
        row["name_candidates"] = catalog.names(e.hash);
        row["name_evidence"] = catalog.names(e.hash).empty() ? "hash-only" : "list-candidate";
        if (r.profile == "re3-legacy" && catalog.names(e.hash).size() == 1)
        {
            row["profile_suffix"] = re3_suffix(catalog.names(e.hash).front());
        }
    }
    else
    {
        row["name_evidence"] = "loose-file";
        row["spelling"] = e.spelling;
        const auto key = normalize_path(std::string(native_prefix(r.options.root)) + e.spelling, r.options.root);
        if (r.profile == "re3-legacy") row["profile_suffix"] = re3_suffix(key);
        row["key"] = key;
    }
    return row;
}

Json describe(const Match& match, bool legacy_re3)
{
    Json out = {{"status", match.status}, {"candidates", match.candidates},
                {"selected", match.selected ? Json(*match.selected) : Json(nullptr)}};
    if (!match.key.empty())
    {
        out["key"] = match.key;
        if (legacy_re3) out["profile_suffix"] = re3_suffix(match.key);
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
        rows.push_back(entry_info(catalog, i, r));
    }
    out["offset"] = start;
    out["next_offset"] = end == count ? Json(nullptr) : Json(end);
    out["entries"] = std::move(rows);
}

int bank_dependencies(Json& out, Catalog& catalog, const Request& request)
{
    const auto graph = load_re3_motion_bank(catalog, request.path);
    out["scope"] = "motion-bank";
    out["unresolved"] = graph.unresolved;
    out["decoded_bytes"] = graph.decoded_bytes;
    auto edges = Json::array();
    const auto leaf = [&](const char* table, const std::optional<std::string>& path, const Match& target) {
        edges.push_back({{"table", table}, {"path", path ? Json(*path) : Json(nullptr)},
                         {"traversal", target.selected ? "leaf" : "skipped"},
                         {"target", describe(target, true)}});
    };
    leaf("motbank.uvar", graph.bank.uvar_path, graph.uvar);
    leaf("motbank.jmap", graph.bank.jmap_path, graph.jmap);
    std::set<std::size_t> seen;
    auto lists = Json::array();
    for (std::size_t i = 0; i < graph.targets.size(); ++i)
    {
        const auto& target = graph.targets[i];
        const auto& row = graph.bank.bank_fields.at(i);
        const bool first = target.selected && seen.insert(*target.selected).second;
        if (first)
        {
            const auto& list = graph.lists.at(*target.selected);
            lists.push_back({{"entry", *target.selected}, {"motions", list.motions.size()},
                             {"tree_slots", list.tree_slots}, {"empty_slots", list.empty_slots}});
        }
        edges.push_back({{"table", "motbank.lists"}, {"ordinal", i}, {"path", graph.bank.list_paths[i]},
                         {"bank_id", row.bank_id}, {"bank_type", row.bank_type},
                         {"bank_type_mask_bits", hex(row.bank_type_mask_bits, 16)},
                         {"traversal", !target.selected ? "skipped" : first ? "followed" : "shared"},
                         {"target", describe(target, true)}});
    }
    out["edges"] = std::move(edges);
    out["lists"] = std::move(lists);
    return graph.unresolved ? 3 : 0;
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
                    {"target", describe(e.target, true)}};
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

Json formats(int argc, char* argv[])
{
    if (argc != 3 && (argc != 5 || std::string_view(argv[3]) != "--game" || !argv[4][0]))
    {
        usage();
    }
    const std::string_view game = argc == 5 ? argv[4] : "";
    Json report = {{"report_version", 1}, {"action", "formats"}};
    auto number_or_null = [](auto value) { return value ? Json(*value) : Json(nullptr); };
    for (const auto& row : format_versions())
    {
        const auto candidate = row.candidate();
        if (game.empty())
        {
            auto& summary = report["games"][row.game];
            if (summary.is_null()) summary = {{"candidates", 0}, {"unresolved", 0}};
            summary[candidate ? "candidates" : "unresolved"].get_ref<Json::number_integer_t&>()++;
        }
        else if (row.game == game)
        {
            report["extensions"][row.extension] = {
                {"global", row.global}, {"global_info", number_or_null(row.global_info)},
                {"individual", number_or_null(row.individual)},
                {"individual_info", number_or_null(row.individual_info)},
                {"candidate", number_or_null(candidate)}};
        }
    }
    if (!game.empty())
    {
        if (!report.contains("extensions")) usage();
        report["game"] = game;
    }
    return report;
}

int run(Json& out, const Request& request)
{
    Catalog catalog(request.mounts, request.options,
                    request.bundled_names ? bundled_names(request.profile) : std::string{});
    out = {{"report_version", 1}, {"action", request.action}, {"profile", request.profile},
           {"entry_count", catalog.entries().size()}, {"duplicate_names", catalog.duplicate_names()},
           {"unmatched_names", catalog.unmatched_names()}, {"prefer_last", request.options.prefer_last}};
    if (request.bundled_names)
    {
        out["name_source"] = ekey_catalog().at("repository");
        out["name_revision"] = ekey_catalog().at("revision");
        out["name_list"] = ekey_catalog().at("profiles").at(request.profile).at("list");
    }
    out["mounts"] = Json::array();
    for (std::size_t i = 0; i < request.mounts.size(); ++i)
    {
        Json mount = {{"id", i}, {"source", request.options.root == PathRoot::X64 ? "x64" : "stm"}};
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
    out["match"] = describe(match, request.profile == "re3-legacy");
    if (!match.selected)
    {
        return 3;
    }
    const auto id = *match.selected;
    out["entry"] = entry_info(catalog, id, request);
    if (request.action == "deps")
    {
        if (match.key.ends_with(".motbank.3")) return bank_dependencies(out, catalog, request);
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
            throw std::runtime_error("Extraction inside a loose mount is disabled.");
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
        auto inspection = inspect_scene_bytes(*bytes, std::nullopt, request.bundled, request.fields, request.graph);
        if (inspection.contains("error"))
        {
            std::cerr << inspection.dump() << '\n';
            return 1;
        }
        if (inspection.contains("graph"))
        {
            std::size_t candidates_left = 65536;
            for (auto& row : inspection.at("graph").at("resources"))
            {
                try
                {
                    const auto key = re3_dependency_key(row.at("path").get<std::string>());
                    const auto target = catalog.resolve(key);
                    if (target.candidates.size() > candidates_left)
                        throw std::runtime_error("Scene resource candidate budget exceeded.");
                    candidates_left -= target.candidates.size();
                    row["match"] = describe(target, true);
                }
                catch (const std::invalid_argument&)
                {
                    row["match"] = {{"status", "unsupported-path"}};
                }
            }
        }
        out["inspection"] = std::move(inspection);
        if ((request.bundled || request.fields || request.graph) &&
            out.at("inspection").at("catalog").at("status") != "non-rt-candidate")
        {
            return 3;
        }
    }
    else if (request.profile == "re3-legacy" && match.key.ends_with(".user.2"))
    {
        out["inspection"] = inspect_user_bytes(*bytes, std::nullopt, request.rank);
    }
    return 0;
}
} // namespace

int handle_resource_command(int argc, char* argv[])
{
    if (argc == 3 && std::string_view(argv[2]) == "profiles")
    {
        std::cout << ekey_catalog().dump(2) << '\n';
        return 0;
    }
    Request request;
    try
    {
        if (argc >= 3 && std::string_view(argv[2]) == "formats")
        {
            std::cout << formats(argc, argv).dump(2) << '\n';
            return 0;
        }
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
