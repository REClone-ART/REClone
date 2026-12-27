#include "offline_data.hpp"
#include "game_resources.hpp"
#include "sha256.hpp"
#include "reclone/scene/scene_metadata.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;
using user_io::Path;
using user_io::hex;
using Registry = rsz::schema::SchemaRegistry;

const Json& manifest()
{
    static const auto data = Json::parse(
#include "manifest.inc"
    );
    return data;
}

const std::string& str(const Json& value)
{
    return value.get_ref<const std::string&>();
}

} // namespace

const Json& game_catalog()
{
    static const auto data = Json::parse(
#include "game_resources.inc"
    );
    return data;
}

// Only compiled manifest entries supply paths and expected digests.
std::string read_offline_table(const Path& root, const std::string& name, const Json& catalog)
{
    const auto& file = catalog.at("files").at(name);
    const auto size = file.at("bytes").get<std::size_t>();
    const Path path = root / name;
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path)))
    {
        throw std::runtime_error("Expected regular offline file: " + name);
    }
    const auto bytes = user_io::read_file(path, size);
    if (bytes.size() != size || sha256(bytes) != str(file.at("sha256")))
    {
        throw std::runtime_error("Offline SHA-256 or size mismatch: " + name);
    }
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

namespace
{
std::string read_data(const Path& root, const std::string& name)
{
    return read_offline_table(root, name, manifest());
}

user_io::Pin schema_pin(const std::string& game, std::string_view variant)
{
    const auto& m = manifest();
    const auto& profile = m.at("games").at(game);
    const auto& path = str(profile.at("schema"));
    const auto& sha = str(m.at("files").at(path).at("sha256"));
    const bool exact = sha == str(profile.at("upstream_sha256"));
    return {user_io::SchemaFormat::Reasy, variant, path,
            str(profile.contains("schema_revision") ? profile.at("schema_revision") :
                m.at(exact ? "revision" : "schema_baseline")), sha, !exact};
}

Json class_info(const Registry& registry, const std::string& name)
{
    const auto* cls = registry.find_by_name(name);
    if (!cls)
    {
        throw std::runtime_error("Missing or ambiguous class: " + name);
    }
    Json fields = Json::array();
    for (const auto& f : cls->fields)
    {
        fields.push_back({{"ordinal", fields.size()}, {"name", f.name}, {"type", f.type_name},
                          {"original_type", f.original_type_name}, {"size", f.size},
                          {"align", f.alignment}, {"array", f.is_array}, {"native", f.is_native}});
    }
    return {{"name", name}, {"type_id", hex(cls->type_id, 8)}, {"crc", hex(cls->crc, 8)},
            {"parent", cls->parent_name}, {"fields", std::move(fields)}};
}

Json scene_info(const scene::SceneMetadata& metadata, const Registry& registry,
                const std::string& selected)
{
    Json out = {{"labels", Json::object()}, {"defaults", Json::array()},
                {"spawner_count", metadata.spawners().size()}};
    for (const auto& [role, label] : metadata.labels())
    {
        out["labels"][role] = label ? Json(*label) : Json(nullptr);
    }
    // Scope these roles to known owners. Other labels remain available as hints.
    const std::pair<const char*, const char*> bindings[] = {
        {"via.GameObject", "draw self"}, {"via.Folder", "folder draw"},
        {"via.Folder", "folder startup"}, {"via.Transform", "parent joint"},
        {"via.Transform", "same joints constraint"}, {"via.Transform", "absolute scaling"}
    };
    for (const auto& [owner, role] : bindings)
    {
        const auto* cls = registry.find_by_name(owner);
        const auto index = cls ? metadata.role_ordinal(*cls, role) : std::nullopt;
        out["roles"][role] = {{"owner", owner}, {"ordinal", index ? Json(*index) : Json(nullptr)}};
    }
    for (const auto& [owner, hints] : metadata.defaults())
    {
        const auto* cls = registry.find_by_name(owner);
        for (const auto& hint : hints)
        {
            const auto idx = cls ? metadata.default_ordinal(*cls, hint) : std::nullopt;
            Json row = {{"owner", owner}, {"aliases", hint.aliases},
                        {"ordinal", idx ? Json(*idx) : Json(nullptr)}};
            std::visit([&](const auto& value) { row["value"] = value; }, hint.value);
            out["defaults"].push_back(std::move(row));
        }
    }
    if (auto rule = metadata.spawners().find(selected); rule != metadata.spawners().end())
    {
        out["spawner"] = Json::parse(rule->second);
    }
    return out;
}

Json inspect(const Path& root, const std::string& game, const std::string& selected,
             const std::string& enum_name)
{
    const auto& m = manifest();
    const auto& tables = game_catalog();
    const auto& resources = tables.at("games").at(game);
    const auto& profile = m.at("games").contains(game) ? m.at("games").at(game) : Json::object();
    Json report = {{"report_version", 1}, {"game", game}, {"game_resource_revision", tables.at("revision")},
                   {"resources", resources},
                   {"schema", nullptr}, {"wrinkle", nullptr}};
    if (!profile.empty()) report["resource_revision"] = m.at("revision");
    if (profile.contains("wrinkle"))
    {
        const auto w = Json::parse(read_data(root, str(profile.at("wrinkle"))));
        if (w.at("format") != 1 || w.at("game") != game ||
            w.at("resource_version") != profile.at("resource_version") ||
            w.at("target") != profile.at("target"))
        {
            throw std::runtime_error("Wrong wrinkle profile.");
        }
        report["wrinkle"] = w;
    }
    if (profile.contains("schema"))
    {
        const auto pin = schema_pin(game, game);
        const Registry registry = user_io::load_pin(root / pin.relative_path, pin);
        const bool exact = !pin.alternate;
        report["schema"] = {{"sha256", pin.digest}, {"revision", pin.revision},
                            {"source", exact ? "seifhassine/REasy" : "REClone-ART/REClone"},
                            {"upstream_sha256", profile.at("upstream_sha256")},
                            {"status", exact ? "exact" : "alternate"}, {"class_count", registry.size()}};
        if (!selected.empty())
        {
            report["class"] = class_info(registry, selected);
        }
        const auto metadata = scene::SceneMetadata::parse(game, read_data(root, "scene_fields.json"),
            read_data(root, "rsz_instance_defaults.json"), read_data(root, "spawned_prefabs.json"));
        report["scene"] = scene_info(metadata, registry, selected);
    }
    else if (!selected.empty())
    {
        throw std::runtime_error("No bundled schema for " + game);
    }
    const auto enums = Json::parse(read_offline_table(root, str(resources.at("enums")), tables));
    report["enum_count"] = enums.size();
    if (!enum_name.empty())
    {
        report["enum"] = {{"name", enum_name}, {"values", enums.at(enum_name)}};
    }
    for (const auto& [id, info] : ekey_catalog().at("profiles").items())
    {
        if (info.value("game", "") != game) continue;
        const auto& path = str(info.at("list"));
        if (ekey_catalog().at("files").at(path).value("optional", false) &&
            std::filesystem::symlink_status(root / path).type() == std::filesystem::file_type::not_found)
        {
            report["available_name_profile"] = id;
            continue;
        }
        const auto names = read_offline_table(root, path, ekey_catalog());
        report["name_count"] = std::ranges::count(names, '\n') + !names.ends_with('\n');
        report["name_profile"] = id;
        report["name_source"] = ekey_catalog().at("repository");
    }
    return report;
}
} // namespace

Path offline_root()
{
    Path exe;
#ifdef _WIN32
    std::wstring name(32768, L'\0');
    const auto size = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
    if (size && size < name.size())
    {
        name.resize(size);
        exe = name;
    }
#elif defined(__APPLE__)
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> name(size);
    if (_NSGetExecutablePath(name.data(), &size) == 0)
    {
        exe = std::filesystem::canonical(name.data());
    }
#else
    exe = std::filesystem::read_symlink("/proc/self/exe");
#endif
    if (exe.empty())
    {
        throw std::runtime_error("Cannot locate executable for offline data.");
    }
    return exe.parent_path() / "resources" / "metadata";
}

std::array<user_io::Pin, 2> bundled_re3_pins()
{
    auto legacy = schema_pin("RE3", "re3-legacy");
    if (legacy.alternate || legacy.digest != user_io::rank_pin().digest)
    {
        throw std::runtime_error("Bundled RE3 profile requires revalidation.");
    }
    return {legacy, schema_pin("RE3RT", "re3-rt")};
}

const Json& ekey_catalog()
{
    static const auto data = Json::parse(
#include "ekey.inc"
    );
    return data;
}

// A missing optional dictionary gives no evidence about membership. An
// installed copy still passes through the usual integrity checks.
Json listed_paths(const std::string& profile, const std::set<std::string>& paths)
{
    const auto& catalog = ekey_catalog();
    const auto path = catalog.at("profiles").at(profile).at("list").get<std::string>();
    if (catalog.at("files").at(path).value("optional", false) &&
        std::filesystem::symlink_status(offline_root() / path).type() == std::filesystem::file_type::not_found)
        return nullptr;
    std::istringstream names(bundled_names(profile));
    std::string line;
    Json listed = Json::object();
    for (const auto& key : paths) listed[key] = false;
    while (std::getline(names, line))
    {
        if (line.ends_with('\r')) line.pop_back();
        if (paths.contains(line)) listed[line] = true;
    }
    return listed;
}

std::string bundled_names(const std::string& profile)
{
    const auto& catalog = ekey_catalog();
    const auto& name = str(catalog.at("profiles").at(profile).at("list"));
    const auto root = offline_root();
    if (catalog.at("files").at(name).value("optional", false) && !std::filesystem::exists(root / name))
        throw std::runtime_error("Install this dictionary with tools/install_path_lists.py --profile " +
                                 profile + " or use --names <file>.");
    return read_offline_table(root, name, catalog);
}

int handle_metadata_command(int argc, char* argv[])
{
    if (argc < 3 || std::string_view(argv[2]) != "inspect")
    {
        return handle_game_resources(argc, argv);
    }
    const auto usage = []() {
        std::cerr << "Usage: reclone metadata inspect --game <game>"
                     " [--root <dir>] [--class <name>] [--enum <name>]\n";
        return 2;
    };
    if (argc < 5)
    {
        return usage();
    }
    std::string game, selected, enum_name, directory;
    for (int i = 3; i < argc; i += 2)
    {
        const std::string_view option = argv[i];
        if (i + 1 == argc || !argv[i + 1][0] || std::string_view(argv[i + 1]).starts_with("--"))
        {
            return usage();
        }
        if (option == "--game" && game.empty()) game = argv[i + 1];
        else if (option == "--class" && selected.empty()) selected = argv[i + 1];
        else if (option == "--enum" && enum_name.empty()) enum_name = argv[i + 1];
        else if (option == "--root" && directory.empty()) directory = argv[i + 1];
        else return usage();
    }
    if (!game_catalog().at("games").contains(game))
    {
        return usage();
    }
    const auto report = inspect(directory.empty() ? offline_root() : Path(directory),
                                game, selected, enum_name);
    std::cout << report.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
