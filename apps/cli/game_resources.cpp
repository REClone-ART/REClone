#include "asset_tables.hpp"
#include "game_resources.hpp"
#include "offline_data.hpp"
#include "sha256.hpp"
#include "reclone/render/re2_texture.hpp"
#include "reclone/resource/game_profile.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;
using user_io::Path;

std::uint32_t number(std::string_view text)
{
    std::uint32_t value{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || !value)
        throw std::runtime_error("Expected a positive decimal resource version.");
    return value;
}

const std::string& str(const Json& value)
{
    return value.get_ref<const std::string&>();
}

Json table(const Path& root, const std::string& path, int format = 1)
{
    auto data = Json::parse(read_offline_table(root, path, game_catalog()));
    if (data.at("format") != format)
        throw std::runtime_error("Unexpected table format for " + path);
    return data;
}

Json identify(const Path& root, const Path& file)
{
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(file)))
        throw std::runtime_error("Expected a regular resource file.");
    const auto suffix = file.extension().string();
    auto type = file.stem().extension().string();
    if (type.size() < 2 || suffix.size() < 2)
        throw std::runtime_error("Expected a filename ending in .type.version.");
    type.erase(0, 1);
    for (auto& c : type) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    const auto version = number(suffix.substr(1));
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    const std::streamoff length = input.tellg();
    std::array<std::byte, 256> bytes{};
    input.seekg(0);
    const auto count = std::min<std::streamoff>(length, bytes.size());
    if (length < 8 || !input.read(reinterpret_cast<char*>(bytes.data()), count))
        throw std::runtime_error("Cannot read the resource header.");
    const auto prefix = std::span(bytes).first(static_cast<std::size_t>(count));
    if (type == "mesh" || type == "tex" || type == "mdf2" ||
        type == "mot" || type == "motlist" || type == "motpack" || type == "mottree" ||
        type == "gui" || type == "jcns" || type == "jntexprgraph" || type == "rtex")
        return identify_asset(root, type, version, prefix, static_cast<std::uintmax_t>(length));

    const std::string folder = type == "clip" ? "clip/" : "bhvt/";
    const auto& catalog = game_catalog();
    const auto match = resource::match_game_header(type, version, prefix,
        static_cast<std::uintmax_t>(length),
        read_offline_table(root, folder + "versions.json", catalog),
        read_offline_table(root, folder + "layouts.json", catalog),
        type == "tmlfsm2" ? read_offline_table(root, "clip/versions.json", catalog) : "");
    return {{"kind", type}, {"version", version}, {"version_in_header", match.version_in_header},
            {"layout", match.layout}, {"header_size", match.header_size},
            {"candidates", match.candidates}, {"evidence", "signature-suffix-and-minimum-header-size"}};
}

Json texture_report(const Path& base, const Path& streaming)
{
    const bool re3 = base.filename().string().ends_with(".tex.190820018");
    const auto read = [re3](const Path& path) {
        if (!path.filename().string().ends_with(re3 ? ".tex.190820018" : ".tex.10") ||
            !std::filesystem::is_regular_file(std::filesystem::symlink_status(path)))
            throw std::runtime_error("Expected a regular texture with the selected legacy suffix.");
        auto bytes = user_io::read_file(path, 32u * 1024 * 1024);
        if (bytes.empty()) throw std::runtime_error("Empty texture file.");
        return bytes;
    };
    const auto low = read(base);
    const auto high = streaming.empty() ? std::vector<std::uint8_t>{} : read(streaming);
    const auto decoded = render::read_legacy_texture(std::as_bytes(std::span(low)), re3 ? 190820018 : 10,
                                                      std::as_bytes(std::span(high)));
    return texture_summary(decoded, !high.empty());
}

Json version_candidates(std::uint32_t version)
{
    Json names = Json::array();
    for (const auto& [id, profile] : game_catalog().at("games").items())
        if (profile.contains("resource_version") && profile.at("resource_version") == version)
            names.push_back(profile.at("label"));
    if (names.empty()) throw std::runtime_error("No game matches this resource version.");
    return {{"resource_version", version}, {"candidates", names}, {"evidence", "resource-version"}};
}

Json render(const Path& root, const std::string& game, const Json& profile, const std::string& pass,
            const std::string& texture, const std::string& rgb)
{
    Json result = Json::object();
    for (const auto key : {"draw_rules", "draw_order", "effect_meshes", "engine_inputs"})
    {
        if (!profile.contains(key)) continue;
        const bool inputs = std::string_view(key) == "engine_inputs";
        const auto format = inputs ? 6 : (std::string_view(key) == "effect_meshes" ? 1 : 3);
        auto data = table(root, str(profile.at(key)), format);
        if (data.at("game") != game || data.at("resource_version") != profile.at("resource_version"))
            throw std::runtime_error("Renderer metadata profile mismatch.");
        if (!inputs)
        {
            result[key] = std::move(data);
            continue;
        }

        result["resource_version"] = data.at("resource_version");
        result["layout_count"] = data.at("layouts").size();
        result["resource_count"] = data.at("resources").size();
        for (const auto& [backend, passes] : data.at("passes").items())
            result["pass_counts"][backend] = passes.size();
        if (pass.empty()) continue;

        // A stage may have buffers, other bindings, material inputs or any
        // combination. Resolve each table independently, keeping backend keys.
        for (const auto& [backend, passes] : data.at("material_passes").items())
            if (passes.contains(pass))
                for (const auto& [stage, names] : passes.at(pass).items())
                    result["stages"][backend][stage]["materials"] = names;
        auto expand = [&](const char* index, const char* sets, const char* records) {
            for (const auto& [backend, passes] : data.at(index).items())
            {
                if (!passes.contains(pass)) continue;
                for (const auto& [stage, set] : passes.at(pass).items())
                {
                    auto& out = result["stages"][backend][stage][records] = Json::array();
                    for (const auto& item : data.at(sets).at(set.get<std::size_t>()))
                        out.push_back(data.at(records).at(item.get<std::size_t>()));
                }
            }
        };
        expand("passes", "pass_sets", "layouts");
        expand("resource_passes", "resource_pass_sets", "resources");
        result["pass"] = pass;
    }
    if (!result.contains("layout_count")) throw std::runtime_error("No render inputs for " + game);
    add_render_tables(result, root, game, pass, texture, rgb);
    if (!pass.empty() && !result.contains("stages") && !result.contains("light_passes"))
        throw std::runtime_error("Unknown render pass: " + pass);
    return result;
}

Json behavior(const Path& root, const std::string& label, const std::string& name)
{
    const auto constructors = table(root, "bhvt/constructors.json");
    const auto authoring = table(root, "bhvt/authoring.json");
    const auto refused = table(root, "bhvt/activator_refused.json");
    const auto& defaults = constructors.at("games").at(label);
    const auto& rules = authoring.at("games").at(label);
    const auto& denied = refused.at("games").at(label);
    const auto& statics = rules.at("static");
    return {{"class", name}, {"constructor_defaults", defaults.contains(name) ? defaults.at(name) : Json(nullptr)},
            {"listed_static", std::find(statics.begin(), statics.end(), name) != statics.end()},
            {"listed_refused", std::find(denied.begin(), denied.end(), name) != denied.end()}};
}

Json timeline(const Path& root, const std::string& label, const std::string& name)
{
    const auto versions = table(root, "clip/versions.json");
    const auto attributes = table(root, "clip/attributes.json");
    const auto dialogue = table(root, "clip/dialogue_tracks.json");
    Json result = Json::object();
    for (const auto& [version, row] : versions.at("versions").items())
    {
        const auto& games = row.at("games");
        if (std::find(games.begin(), games.end(), label) != games.end())
            result["versions"][version] = row;
    }
    if (!result.contains("versions")) throw std::runtime_error("No timeline version for " + label);
    result["property_types"] = table(root, "clip/property_types.json");
    result["interpolations"] = table(root, "clip/interpolations.json");
    if (dialogue.at("games").contains(label))
        result["dialogue_tracks"] = dialogue.at("games").at(label);
    if (!name.empty())
    {
        auto key = label;
        if (key == "MH Wilds") key = "MHWilds";
        if (key == "Onimusha WotS") key = "OnimushaWOTS";
        if (key == "PRAGMATA") key = "Pragmata";
        std::erase(key, ' ');
        result["class"] = name;
        result["attributes"] = attributes.at("games").at(key).at(name);
    }
    return result;
}

int usage()
{
    std::cerr << "Usage: reclone metadata games\n"
                 "  metadata inspect --game <game> [--enum <name>] [--class <name>] [--root <dir>]\n"
                 "  metadata identify <file.type.version> [--root <dir>]\n"
                 "  metadata identify --resource-version <number>\n"
                 "  metadata texture <file.tex.10|file.tex.190820018> [--streaming <matching-file>]\n"
                 "  metadata render --game <game> [--pass <name>] [--texture <code>] [--rgb R,G,B] [--root <dir>]\n"
                 "  metadata behavior --game <game> --class <name> [--root <dir>]\n"
                 "  metadata clip --game <game> [--class <name>] [--root <dir>]\n";
    return 2;
}
} // namespace

Json texture_summary(const render::LegacyTexture& decoded, bool paired)
{
    Json mips = Json::array();
    for (const auto& mip : decoded.levels)
        mips.push_back({{"width", mip.width}, {"height", mip.height}, {"rgba_sha256", sha256(mip.rgba)}});
    return {{"dxgi_format", decoded.dxgi_format}, {"srgb", decoded.srgb()},
            {"streaming_flag", decoded.has_streaming_sibling}, {"paired", paired},
            {"mips", std::move(mips)}};
}

int handle_game_resources(int argc, char* argv[])
{
    if (argc < 3) return usage();
    const std::string_view command = argv[2];
    if (command == "texture")
    {
        if (argc != 4 && !(argc == 6 && std::string_view(argv[4]) == "--streaming" && argv[5][0]))
            return usage();
        std::cout << texture_report(argv[3], argc == 6 ? Path(argv[5]) : Path{}).dump(2) << '\n';
        return 0;
    }
    if (command == "tables" || command == "table" || command == "sound" ||
        command == "config" || command == "motion")
        return handle_asset_tables(argc, argv);
    const auto& catalog = game_catalog();
    const auto& games = catalog.at("games");
    Json report;
    if (command == "games" && argc == 3)
        report = {{"games", games}};
    else if (command == "identify" && argc == 5 && std::string_view(argv[3]) == "--resource-version")
        report = version_candidates(number(argv[4]));
    else if (command == "identify" && (argc == 4 || (argc == 6 && std::string_view(argv[4]) == "--root")))
        report = identify(argc == 6 ? Path(argv[5]) : offline_root(), argv[3]);
    else
    {
        std::string game, selected, root, texture, rgb;
        for (int i = 3; i < argc; i += 2)
        {
            const std::string_view key = argv[i];
            if (i + 1 >= argc || !argv[i+1][0] || std::string_view(argv[i+1]).starts_with("--"))
                return usage();
            if (key == "--game" && game.empty()) game = argv[i+1];
            else if (key == "--root" && root.empty()) root = argv[i+1];
            else if (command == "render" && key == "--texture" && texture.empty()) texture = argv[i+1];
            else if (command == "render" && key == "--rgb" && rgb.empty()) rgb = argv[i+1];
            else if (key == (command == "render" ? "--pass" : "--class") && selected.empty())
                selected = argv[i+1];
            else return usage();
        }
        if (!games.contains(game)) return usage();
        const auto& profile = games.at(game);
        const auto& label = str(profile.at("label"));
        const Path directory = root.empty() ? offline_root() : Path(root);
        if (game != "RE3" && (!texture.empty() || !rgb.empty())) return usage();
        if (command == "render") report = render(directory, game, profile, selected, texture, rgb);
        else if (command == "behavior" && !selected.empty()) report = behavior(directory, label, selected);
        else if (command == "clip") report = timeline(directory, label, selected);
        else return usage();
        report["game"] = game;
    }
    report["revision"] = catalog.at("revision");
    std::cout << report.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
