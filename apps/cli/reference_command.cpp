#include "reference_command.hpp"
#include "offline_data.hpp"
#include "game_resources.hpp"
#include "reclone/resource/format_versions.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;
using Path = std::filesystem::path;

constexpr char manifest[] =
#include "re3_references.inc"
;

const Json& catalog()
{
    static const Json data = Json::parse(
#include "format_catalog.inc"
    );
    return data;
}

Json verify(const Path& root)
{
    const auto& pins = catalog();
    for (const auto& [name, pin] : pins.at("files").items())
    {
        (void)read_offline_table(root, name, pins);
    }
    return {{"repository", pins.at("repository")}, {"revision", pins.at("revision")},
            {"verified_files", pins.at("files").size()}};
}

Json inspect(const Path& root, const std::string& game, const std::string& key, bool legacy)
{
    const auto& pins = catalog();
    Json report = {{legacy ? "profile" : "game", legacy ? "re3-legacy" : game},
                   {"revision", pins.at("revision")}, {"repository", pins.at("repository")},
                   {"patches_applied", 0}, {"verified_files", Json::array()}, {"matches", Json::object()}};
    if (!key.empty())
    {
        report["lookup"] = key;
    }
    auto group = [&](const std::string& category, const Json& entries) {
        report["counts"][category] = entries.size();
        if (!key.empty() && entries.contains(key))
        {
            report["matches"][category] = entries.at(key);
        }
    };
    if (!legacy)
    {
        const std::string name = "global/file_extensions.json";
        const auto tables = Json::parse(read_offline_table(root, name, pins));
        group("global_extensions", tables.at(game).at("Info"));
        report["verified_files"].push_back(name);
    }
    const auto prefix = game + "/";
    for (const auto& [path, pin] : pins.at("files").items())
    {
        if (!path.starts_with(prefix)) continue;
        const auto name = path.substr(prefix.size());
        const auto bytes = read_offline_table(root, path, pins);
        report["verified_files"].push_back(legacy ? name : path);
        if (name.ends_with(".list"))
        {
            // These are comparison lists. Only the Ekey catalog selects mount names.
            report["counts"]["path_list_lines"] = std::count(bytes.begin(), bytes.end(), '\n') +
                (!bytes.empty() && bytes.back() != '\n');
            continue;
        }
        const auto doc = Json::parse(bytes);
        if (name == "file_extensions.json")
        {
            if (legacy && doc.at("Versions") != Json::parse(manifest).at("versions"))
            {
                throw std::runtime_error("RE3 version map disagrees with the compiled profile.");
            }
            group("extensions", doc.at("Info"));
        }
        else if (name == "il2cpp_cache.json")
        {
            report["cache_version"] = doc.at("CacheVersion");
            group("enums", doc.at("Enums"));
            group("subclass_lists", doc.at("Subclasses"));
        }
        else if (name == "rsz_template.json" || name == "rszsf6.json")
        {
            group("schema_ids", doc);
        }
        else if (name == "efx_structs.json" || name == "efx_structs_base.json")
        {
            const std::string kind = name == "efx_structs_base.json" ? "base_effect_" : "effect_";
            group(kind + "attributes", doc.at("AttributeTypes"));
            group(kind + "structs", doc.at("Structs"));
            group(kind + "enums", doc.at("Enums"));
        }
        else if (name == "pfb_ref_props.json")
        {
            group("prefab_classes", doc);
            std::size_t properties = 0, detected = 0;
            for (const auto& fields : doc)
            {
                for (const auto& field : fields)
                {
                    ++properties;
                    detected += field.value("AutoDetected", false);
                }
            }
            report["counts"]["prefab_properties"] = properties;
            report["counts"]["auto_detected_properties"] = detected;
        }
        else if (name == "rsz_patch.json")
        {
            group("patch_classes", doc);
            std::size_t patches = 0;
            for (const auto& entry : doc)
            {
                patches += entry.at("FieldPatches").size();
            }
            report["counts"]["field_patches"] = patches;
        }
    }
    return report;
}
} // namespace

int handle_reference_command(int argc, char* argv[])
{
    const bool check = argc == 4 && std::string_view(argv[2]) == "verify";
    const bool inspect_args = (argc == 6 || argc == 8) && std::string_view(argv[2]) == "inspect";
    const bool legacy = inspect_args && std::string_view(argv[4]) == "--profile" &&
                        std::string_view(argv[5]) == "re3-legacy";
    const bool known_game = inspect_args && std::string_view(argv[4]) == "--game" &&
        std::ranges::any_of(resource::format_versions(), [&](const auto& row) { return row.game == argv[5]; });
    if ((!check && !legacy && !known_game) || !argv[3][0] ||
        (std::string_view(argv[3]).starts_with("--") && std::string_view(argv[3]) != "--bundled") ||
        (argc == 8 && (std::string_view(argv[6]) != "--lookup" || !argv[7][0] ||
                       std::string_view(argv[7]).starts_with("--"))))
    {
        std::cerr << "Usage: reclone reference inspect <root|--bundled> "
                     "(--game <key> | --profile re3-legacy) [--lookup <name>]\n"
                     "       reclone reference verify <root|--bundled>\n";
        return 2;
    }
    const auto root = std::string_view(argv[3]) == "--bundled" ?
        offline_root().parent_path() / "format_profiles" : Path(argv[3]);
    const auto report = check ? verify(root) :
        inspect(root, legacy ? "re3" : argv[5], argc == 8 ? argv[7] : "", legacy);
    std::cout << report.dump(2) << '\n';
    return argc == 8 && report.at("matches").empty() ? 3 : 0;
}
} // namespace reclone::cli
