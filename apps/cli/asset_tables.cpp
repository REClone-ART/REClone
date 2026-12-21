#include "asset_tables.hpp"
#include "game_resources.hpp"
#include "offline_data.hpp"
#include "reclone/render/re3_render_profile.hpp"
#include "reclone/resource/game_profile.hpp"
#include "reclone/resource/sound_index.hpp"
#include "reclone/resource/path.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <sstream>
#include <unordered_set>
#include <string_view>
#include <utility>
#include <vector>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;
using user_io::Path;

const std::string& str(const Json& value)
{
    return value.get_ref<const std::string&>();
}

const Json& game_tables(const std::string& game)
{
    return asset_catalog().at("games").at(game);
}

std::string shared(const Path& root, const std::string& key)
{
    return read_offline_table(root, str(asset_catalog().at("shared").at(key)), asset_catalog());
}

// Only the explicitly compared tables can switch revision. Reuse the two
// original catalogs' authenticated file records for the older side.
const Json& comparison_catalog(const std::string& revision)
{
    static const auto newer = Json::parse(
#include "variants.inc"
    );
    static const auto older = [] {
        Json result = {{"revision", asset_catalog().at("revision")}};
        const auto add_group = [&](const Json& tables, Json& group, const std::string& game) {
            for (const auto& [key, path] : tables.items())
            {
                const auto& variant = newer.at("files").at(str(path));
                const auto& source = str(variant.at("source"));
                const auto& original = asset_catalog().at("files").contains(source)
                    ? asset_catalog() : game_catalog();
                const auto& pin = original.at("files").at(source);
                if (pin.value("revision", str(original.at("revision"))) != str(result.at("revision")) ||
                    variant.value("game", std::string{}) != game)
                    throw std::runtime_error("Mismatched metadata comparison baseline.");
                group[key] = source;
                result["files"][source] = pin;
            }
        };
        add_group(newer.at("shared"), result["shared"], {});
        for (const auto& [game, tables] : newer.at("games").items())
            add_group(tables, result["games"][game], game);
        return result;
    }();
    for (const auto* catalog : {&older, &newer})
    {
        const auto& sha = str(catalog->at("revision"));
        if (revision == sha || revision == sha.substr(0, 7)) return *catalog;
    }
    throw std::runtime_error("Unknown metadata comparison revision.");
}

Json lookup(const Json& catalog, const Path& root, const std::string& game, const std::string& name,
            const std::string& pointer)
{
    const auto& group = game.empty() ? catalog.at("shared") : catalog.at("games").at(game);
    if (!group.contains(name) || name == "sound")
        throw std::runtime_error("No JSON table for this scope. Use metadata tables or metadata sound.");
    const auto& path = str(group.at(name));
    const auto& pin = catalog.at("files").at(path);
    if (pin.contains("game") && pin.at("game") != game)
        throw std::runtime_error("Wrong game for this asset table.");
    auto data = Json::parse(read_offline_table(root, path, catalog));
    if (pin.contains("format"))
    {
        auto owner = str(data.at("game"));
        for (auto& c : owner)
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        if (owner != game || data.at("format") != pin.at("format") ||
            data.at("resource_version") != game_catalog().at("games").at(game).at("resource_version"))
            throw std::runtime_error("Asset table profile mismatch.");
    }
    return {{"path", path}, {"sha256", pin.at("sha256")}, {"pointer", pointer},
            {"revision", pin.value("revision", str(catalog.at("revision")))},
            {"value", data.at(Json::json_pointer(pointer))}};
}

// REasy uses mixed case in the clip and EFX tables, uppercase in the
// character tables and display labels in the EFX version map.
Json configuration(const Path& root, const std::string& game)
{
    const auto& label = game_catalog().at("games").at(game).at("label");
    const auto& shared_files = asset_catalog().at("shared");
    const auto& pins = asset_catalog().at("files");
    const auto& revision = pins.at(str(shared_files.at("character_catalogs"))).at("revision");
    auto load = [&](const std::string& name) {
        if (pins.at(str(shared_files.at(name))).at("revision") != revision)
            throw std::runtime_error("Configuration table revisions disagree.");
        return Json::parse(shared(root, name));
    };
    Json out = {{"revision", revision}, {"settings", Json::object()}, {"effects", Json::object()}};
    auto& settings = out["settings"];
    const auto owner = game == "MHWS" ? "MHWILDS" : game;
    for (const auto key : {"character_catalogs", "joint_constraints", "joint_setters",
                           "material_variations", "model_conditions", "scene_folder_options",
                           "startup_draw_requests", "clip.box_keys", "efx.game_files"})
    {
        const auto data = load(key);
        const auto& rows = data.contains("games") ? data.at("games") : data;
        for (const auto& [name, row] : rows.items())
        {
            auto canonical = name;
            for (auto& c : canonical)
                if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            if (canonical == owner) settings[key] = row;
        }
    }

    const auto versions = load("efx.versions");
    for (const auto& [version, spec] : versions.at("versions").items())
    {
        const auto& games = spec.at("games");
        if (std::find(games.begin(), games.end(), label) == games.end()) continue;
        auto& effect = out["effects"][version];
        const auto& container = str(spec.at("container"));
        effect["container"] = container;
        effect["enums"] = spec.at("enums");
        effect["header"] = load("efx.layouts").at("containers").at(container).at("header");
        for (const auto key : {"playback", "motion", "gpu_motion"})
        {
            const auto table = load(std::string("efx.") + key);
            if (!table.at("versions").contains(version)) continue;
            const auto& family = table.at("versions").at(version);
            if (!table.at("families").contains(str(family)))
                throw std::runtime_error("Unknown effect family.");
            effect[key] = family;
        }
    }
    if (game == "RE3")
    {
        const auto& catalog = ekey_catalog();
        const auto& spec = catalog.at("profiles").at("re3-legacy");
        std::istringstream input(read_offline_table(root, str(spec.at("list")), catalog));
        std::unordered_set<std::string> names;
        std::string line;
        while (std::getline(input, line))
        {
            if (line.ends_with('\r')) line.pop_back();
            if (!line.empty()) names.insert(resource::normalize_path(line));
        }
        out["name_revision"] = catalog.at("revision");
        auto resolve = [&](const std::string& path) {
            const auto key = resource::re3_dependency_key(path);
            out["candidates"].push_back({{"path", path}, {"key", key},
                {"hash", user_io::hex(resource::path_hash(key), 16)}, {"listed", names.contains(key)}});
        };
        for (const auto& group : settings.at("character_catalogs"))
            for (const auto& path : group.at("files")) resolve(str(path));
        for (const auto& path : settings.at("efx.game_files")) resolve(str(path));
    }
    return out;
}

// Each derived family replaces the rules as a unit. Key entries override
// individual codes within a kind. Preserve the other inherited codes.
Json track_family(const Json& families, std::string name)
{
    std::vector<const Json*> chain;
    for (;;)
    {
        if (chain.size() >= families.size())
            throw std::runtime_error("Cyclic motion track family.");
        const auto& family = families.at(name);
        chain.push_back(&family);
        if (!family.contains("extends")) break;
        name = str(family.at("extends"));
    }
    Json resolved = Json::object();
    for (auto it = chain.rbegin(); it != chain.rend(); ++it)
    {
        const auto& row = **it;
        if (row.contains("rules")) resolved["rules"] = row.at("rules");
        for (const auto& [kind, codes] : row.at("keys").items())
            for (const auto& [code, spec] : codes.items())
                resolved["keys"][kind][code] = spec;
    }
    return resolved;
}

Json motion(const Path& root, const std::string& game)
{
    const auto& label = game_catalog().at("games").at(game).at("label");
    const auto versions = Json::parse(shared(root, "motion.versions"));
    const auto tracks = Json::parse(shared(root, "motion.tracks"));
    const auto sequence = Json::parse(shared(root, "motion.sequence_tracks"));
    const auto controllers = Json::parse(shared(root, "motion.controllers"));
    Json out = {{"mot", Json::object()}, {"motlist", Json::object()}, {"motpack", Json::object()},
                {"controllers", Json::object()}, {"sequence", nullptr}};
    for (const auto& [version, row] : versions.at("mot").items())
    {
        const auto& games = row.at("games");
        if (std::find(games.begin(), games.end(), label) == games.end()) continue;
        auto& profile = out["mot"][version] = row;
        profile["encoding"] = track_family(tracks.at("families"), str(row.at("keys")));
    }
    if (out.at("mot").empty()) throw std::runtime_error("No motion profile for " + game);
    for (const auto kind : {"motlist", "motpack"})
        for (const auto& [version, row] : versions.at(kind).items())
            if (out.at("mot").contains(row.at("mot").dump())) out[kind][version] = row;
    const auto key = game == "MHWS" ? "MHWILDS" : game;
    if (sequence.at("games").contains(key)) out["sequence"] = sequence.at("games").at(key);
    for (const auto& [name, row] : controllers.items())
        if (row.contains("types") && row.at("types").contains(key))
            out["controllers"][name] = row.at("types").at(key);
    return out;
}

Json sound(const Path& root, const std::string& game, const std::string& source)
{
    std::optional<std::uint32_t> id;
    if (!source.empty())
    {
        std::uint32_t value{};
        const auto end = source.data() + source.size();
        const auto parsed = std::from_chars(source.data(), end, value);
        if (parsed.ec != std::errc{} || parsed.ptr != end)
            throw std::runtime_error("Expected a decimal uint32 source ID.");
        id = value;
    }
    const auto& path = str(game_tables(game).at("sound"));
    const auto& pin = asset_catalog().at("files").at(path);
    const auto data = read_offline_table(root, path, asset_catalog());
    const auto index = resource::inspect_sound_index(data, pin.at("uncompressed_bytes").get<std::size_t>(),
                                                    str(pin.at("game")), id);
    Json report = {{"bank_count", index.bank_count}, {"source_count", index.source_count},
                   {"event_record_count", index.record_count}, {"schema", 11}};
    if (id)
    {
        report["source"] = *id;
        report["found"] = index.found;
        auto& events = report["events"] = Json::array();
        for (const auto& event : index.events)
            events.push_back({{"bank", event.bank}, {"event", event.id}});
    }
    return report;
}

std::array<std::uint8_t, 3> parse_rgb(std::string_view text)
{
    std::array<std::uint8_t, 3> result{};
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        const auto comma = text.find(',');
        const auto part = text.substr(0, comma);
        const auto end = part.data() + part.size();
        const auto parsed = std::from_chars(part.data(), end, result[i]);
        if (parsed.ec != std::errc{} || parsed.ptr != end ||
            (comma == text.npos) != (i == result.size() - 1))
            throw std::runtime_error("Expected three RGB bytes separated by commas.");
        if (comma != text.npos) text.remove_prefix(comma + 1);
    }
    return result;
}

void add_re3_render_profile(Json& report, const Path& root, const std::string& texture,
                            const std::string& rgb)
{
    const auto& catalog = asset_catalog();
    auto load = [&](const char* key) {
        const auto path = game_tables("RE3").at(key).get<std::string>();
        report["render_table_revisions"][key] = catalog.at("files").at(path).at("revision");
        return read_offline_table(root, path, catalog);
    };
    const auto profile = render::Re3RenderProfile::parse(load("texture_kinds"), load("surface_outputs"),
                                                         load("display_response"), load("sss_profiles"));
    report["texture_kind_count"] = profile.kinds.size();
    report["surface_target_count"] = profile.targets.size();
    report["sss_profile"] = {{"path", profile.sss.path}, {"record_bytes", profile.sss.record_bytes},
                             {"bake_slots", profile.sss.bake_slots}, {"record_count", profile.sss.record_count}};
    if (!texture.empty())
    {
        const auto found = profile.kinds.find(texture);
        if (found == profile.kinds.end()) throw std::runtime_error("Unknown RE3 texture kind.");
        const auto& kind = found->second;
        report["texture"] = {{"code", texture}, {"type", kind.type},
                             {"lanes", kind.lanes.empty() ? Json(nullptr) : Json(kind.lanes)}};
    }
    if (!rgb.empty())
    {
        const auto input = parse_rgb(rgb);
        report["display_response"] = {{"rgb", input}, {"levels", profile.response(input)}};
    }
    if (!report.contains("light_passes")) return;
    for (auto& pass : report.at("light_passes"))
    {
        if (!pass.contains("reads")) continue;
        for (auto& read : pass.at("reads"))
        {
            const auto& source = read.at("source");
            if (source.at("kind") != "gbuffer") continue;
            const auto& value = str(source.at("value"));
            unsigned index{};
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, index);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
                throw std::runtime_error("Invalid G-buffer index.");
            const auto* target = profile.surface("gbuffer", index);
            if (!target || std::find(target->read_as.begin(), target->read_as.end(), str(read.at("name"))) ==
                           target->read_as.end())
                throw std::runtime_error("Inconsistent RE3 surface binding.");
            read["surface"] = {{"slot", target->slot},
                               {"unblended_format", target->unblended_format ? Json(*target->unblended_format) : Json(nullptr)},
                               {"blended_format", target->blended_format ? Json(*target->blended_format) : Json(nullptr)}};
        }
    }
}

int usage()
{
    std::cerr << "Usage: reclone metadata tables [--game <key>] [--revision <sha>]\n"
                 "  metadata table --name <table> [--game <key>] [--revision <sha>] [--pointer <JSON pointer>] [--root <dir>]\n"
                 "  metadata config --game <key> [--root <dir>]\n"
                 "  metadata motion --game <key> [--root <dir>]\n"
                 "  metadata sound --game <key> [--source <id>] [--root <dir>]\n";
    return 2;
}
} // namespace

const Json& asset_catalog()
{
    static const auto data = Json::parse(
#include "asset_tables.inc"
    );
    return data;
}

Json identify_asset(const Path& root, const std::string& kind, std::uint32_t version,
                    std::span<const std::byte> prefix, std::uintmax_t file_size)
{
    resource::AssetHeader decoded;
    if (kind == "mesh" || kind == "tex" || kind == "mdf2")
        decoded = resource::read_legacy_render_header(kind, version, prefix, file_size);
    else
    {
        const auto group = kind.starts_with("mot") ? std::string("motion") : kind;
        const auto layouts = shared(root, group + ".layouts");
        const auto versions = group == "rtex" || group == "jntexprgraph" ? std::string{} :
                              shared(root, group + ".versions");
        decoded = resource::read_asset_header(kind, version, prefix, layouts, versions);
    }
    const auto& match = decoded.match;
    Json fields = Json::object();
    for (const auto& field : decoded.fields)
    {
        Json row = {{"offset", field.offset}, {"type", field.type}, {"bits", field.bits}};
        if (field.type == "f32")
        {
            const auto v = std::bit_cast<float>(static_cast<std::uint32_t>(field.bits));
            row["value"] = std::isfinite(v) ? Json(v) : Json(nullptr);
        }
        else row["value"] = field.bits;
        fields[field.name] = std::move(row);
    }
    return {{"kind", kind}, {"version", version}, {"version_in_header", match.version_in_header},
            {"layout", match.layout}, {"header_size", match.header_size},
            {"candidates", match.candidates}, {"evidence", "header-only"}, {"fields", std::move(fields)}};
}

void add_render_tables(Json& report, const Path& root, const std::string& game, const std::string& pass,
                       const std::string& texture, const std::string& rgb)
{
    if (!asset_catalog().at("games").contains(game)) return;
    const auto& files = game_tables(game);
    if (files.contains("light_passes"))
    {
        const auto lighting = lookup(asset_catalog(), root, game, "light_passes", "/passes");
        for (const auto& entry : lighting.at("value"))
        {
            if (pass.empty())
                report["light_passes"].push_back({{"name", entry.at("name")}, {"role", entry.at("role")}});
            else if (entry.at("name") == pass)
                report["light_passes"].push_back(entry);
        }
    }
    if (game == "RE3") add_re3_render_profile(report, root, texture, rgb);
    if (!files.contains("sampler_states")) return;
    const auto samplers = lookup(asset_catalog(), root, game, "sampler_states", "/states");
    const auto& states = samplers.at("value");
    report["sampler_state_count"] = states.size();
    if (!report.contains("stages")) return;
    for (auto& backend : report.at("stages"))
        for (auto& stage : backend)
        {
            if (!stage.contains("resources")) continue;
            for (auto& binding : stage.at("resources"))
            {
                if (binding.at("table") != "sampler") continue;
                const auto& name = str(binding.at("resource").at("name"));
                binding["sampler_state"] = states.contains(name) ? states.at(name) : Json(nullptr);
            }
        }
}

int handle_asset_tables(int argc, char* argv[])
{
    const std::string_view command = argv[2];
    std::map<std::string, std::string> options;
    for (int i = 3; i < argc; i += 2)
    {
        const std::string_view key = argv[i];
        if (key != "--game" && !(key == "--root" && command != "tables") &&
            !(key == "--revision" && (command == "tables" || command == "table")) &&
            !(command == "table" && (key == "--name" || key == "--pointer")) &&
            !(command == "sound" && key == "--source")) return usage();
        if (i + 1 >= argc || !argv[i + 1][0] || std::string_view(argv[i + 1]).starts_with("--") ||
            !options.emplace(argv[i], argv[i + 1]).second) return usage();
    }
    const auto& game = options["--game"];
    const auto& catalog = options.contains("--revision") ? comparison_catalog(options.at("--revision")) : asset_catalog();
    const bool has_tables = (command == "tables" || command == "table") &&
                            catalog.at("games").contains(game);
    if (!game.empty() && !has_tables &&
        (options.contains("--revision") || !game_catalog().at("games").contains(game))) return usage();
    Json report;
    if (command == "tables")
    {
        report["tables"] = game.empty() ? catalog.at("shared") : catalog.at("games").at(game);
        for (const auto& [key, path] : report.at("tables").items())
        {
            const auto& pin = catalog.at("files").at(str(path));
            if (pin.contains("revision")) report["revision_overrides"][key] = pin.at("revision");
        }
    }
    else
    {
        const auto root = options.contains("--root") ? Path(options.at("--root")) : offline_root();
        if (command == "table" && options.contains("--name"))
            report = lookup(catalog, root, game, options.at("--name"), options["--pointer"]);
        else if (command == "config" && !game.empty()) report = configuration(root, game);
        else if (command == "motion" && !game.empty()) report = motion(root, game);
        else if (command == "sound" && !game.empty()) report = sound(root, game, options["--source"]);
        else return usage();
    }
    if (!game.empty()) report["game"] = game;
    if (command != "table" && command != "config") report["revision"] = catalog.at("revision");
    std::cout << report.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
