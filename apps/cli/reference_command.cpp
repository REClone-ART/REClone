#include "reference_command.hpp"
#include "offline_data.hpp"
#include "sha256.hpp"
#include "user_io.hpp"

#include <nlohmann/json.hpp>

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

Json read_reference(const Path& root, const std::string& name, const Json& pin)
{
    const auto path = root / "re3" / name;
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path)))
    {
        throw std::runtime_error("Expected regular RE3 reference file: " + name);
    }
    const auto size = pin.at("size").get<std::size_t>();
    const auto data = user_io::read_file(path, size);
    if (data.size() != size || sha256(data) != pin.at("sha256").get<std::string>())
    {
        throw std::runtime_error("RE3 reference size or SHA-256 mismatch: " + name);
    }
    return Json::parse(data);
}

Json inspect(const Path& root, const std::string& key)
{
    const auto pins = Json::parse(manifest);
    Json report = {{"profile", pins.at("profile")}, {"revision", pins.at("revision")},
                   {"repository", pins.at("repository")}, {"patches_applied", 0},
                   {"verified_files", Json::array()}, {"matches", Json::object()}};
    if (!key.empty())
    {
        report["lookup"] = key;
    }
    auto group = [&](const char* category, const Json& entries) {
        report["counts"][category] = entries.size();
        if (!key.empty() && entries.contains(key))
        {
            report["matches"][category] = entries.at(key);
        }
    };
    for (const auto& [name, pin] : pins.at("files").items())
    {
        const auto doc = read_reference(root, name, pin);
        report["verified_files"].push_back(name);
        if (name == "file_extensions.json")
        {
            if (doc.at("Versions") != pins.at("versions"))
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
        else if (name == "efx_structs.json")
        {
            group("effect_attributes", doc.at("AttributeTypes"));
            group("effect_structs", doc.at("Structs"));
            group("effect_enums", doc.at("Enums"));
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
    if ((argc != 6 && argc != 8) || std::string_view(argv[2]) != "inspect" ||
        !argv[3][0] || (std::string_view(argv[3]).starts_with("--") && std::string_view(argv[3]) != "--bundled") ||
        std::string_view(argv[4]) != "--profile" || std::string_view(argv[5]) != "re3-legacy" ||
        (argc == 8 && (std::string_view(argv[6]) != "--lookup" || !argv[7][0] ||
                       std::string_view(argv[7]).starts_with("--"))))
    {
        std::cerr << "Usage: reclone reference inspect <root|--bundled> --profile re3-legacy [--lookup <name>]\n";
        return 2;
    }
    const auto root = std::string_view(argv[3]) == "--bundled" ?
        offline_root().parent_path() / "format_profiles" : Path(argv[3]);
    const auto report = inspect(root, argc == 8 ? argv[7] : "");
    std::cout << report.dump(2) << '\n';
    return argc == 8 && report.at("matches").empty() ? 3 : 0;
}
} // namespace reclone::cli
