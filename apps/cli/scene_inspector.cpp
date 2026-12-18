#include "scene_inspector.hpp"
#include "scene_field_report.hpp"
#include "offline_data.hpp"
#include "sha256.hpp"
#include "user_io.hpp"
#include "reclone/scene/re3_scene_reader.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;
using user_io::hex;
using user_io::Path;

Json path_info(const scene::ScenePath& path)
{
    if (!path.file_offset)
    {
        return nullptr;
    }
    return {{"file_offset", path.file_offset}, {"text", path.utf8}};
}

Json error_report(const scene::SceneError& error)
{
    return {{"error", {{"code", error.code}, {"section", error.section},
                       {"file_offset", error.file_offset}, {"message", error.message}}}};
}

int usage()
{
    std::cerr << "Usage: reclone scene inspect <file> --profile re3-legacy"
              << " [--catalog <validation-dir> | [--bundled] [--fields] [--graph]] [--json]\n";
    return 2;
}
} // namespace

Json inspect_scene_bytes(std::span<const std::uint8_t> bytes, const std::optional<Path>& catalog,
                         bool bundled, bool fields, bool graph)
{
    const auto parsed = scene::Re3SceneReader{}.read(bytes);
    if (!parsed.succeeded())
    {
        return error_report(*parsed.error);
    }
    const auto& d = *parsed.document;
    const auto& rsz = d.rsz;
    const auto base = d.rsz_offset();
    if (base > bytes.size() || !std::ranges::equal(d.prefix, bytes.first(base)) ||
        !std::ranges::equal(rsz.raw_data, bytes.subspan(base)))
    {
        throw std::runtime_error("Scene preservation check failed.");
    }

    std::vector<std::string> labels;
    Json comparison;
    rsz::schema::SchemaRegistry registry;
    if (bundled || fields || graph)
    {
        if (catalog)
        {
            throw std::invalid_argument("Select only one scene catalog.");
        }
        const auto profiles = bundled_re3_pins();
        comparison = user_io::compare_catalog(rsz, offline_root(), &labels, profiles,
                                              (fields || graph) ? &registry : nullptr);
        comparison["mode"] = "bundled";
        // Only the exact legacy pin can supply labels. The alternate RT
        // snapshot can veto a match but cannot authorize any decoder.
        auto& snapshots = comparison.at("snapshots");
        for (std::size_t i = 0; i < profiles.size(); ++i)
        {
            snapshots.at(i)["repository"] = profiles[i].alternate ? "REClone-ART/REClone" : "seifhassine/REasy";
            snapshots.at(i)["alternate"] = profiles[i].alternate;
        }
    }
    else
    {
        comparison = user_io::compare_catalog(rsz, catalog, &labels);
    }
    const auto& h = rsz.header;
    Json report = {
        {"report_version", 1}, {"profile", "re3-legacy"}, {"layout", "SCN.20"},
        {"sha256", sha256(bytes)}, {"size", bytes.size()}, {"bytes_preserved", true},
        {"catalog", std::move(comparison)},
        {"counts", {{"game_objects", d.objects.size()}, {"components", d.component_count},
                    {"folders", d.folders.size()}, {"resources", d.resources.size()},
                    {"prefabs", d.prefabs.size()}, {"userdata", d.userdata.size()},
                    {"external_userdata", d.external.size()},
                    {"unclaimed_slots", d.unclaimed_slots}}},
        {"file_offsets", {{"game_objects", scene::Re3SceneReader::header_size},
                          {"folders", d.folder_offset}, {"resources", d.resource_offset},
                          {"prefabs", d.prefab_offset}, {"userdata", d.userdata_offset},
                          {"rsz", base}}},
        {"rsz", {{"version", h.version}, {"fields_decoded", false},
                 {"object_table", rsz.object_table}, {"instance_count", rsz.instances.size()},
                 {"relative_offsets", {{"objects", *h.object_table_offset},
                                       {"instances", *h.instance_info_offset},
                                       {"userdata", *h.userdata_info_offset},
                                       {"payload", *h.data_offset}}},
                 {"payload_size", rsz.data.size()}, {"instances", Json::array()},
                 {"external_userdata", Json::array()}}}
    };
    for (const char* name : {"game_objects", "folders", "resources", "prefabs", "userdata"})
    {
        report[name] = Json::array();
    }
    auto& instances = report["rsz"]["instances"];
    for (std::size_t i = 0; i < rsz.instances.size(); ++i)
    {
        const auto& row = rsz.instances[i];
        Json item = {{"index", i}, {"type_id", hex(*row.type_id, 8)}, {"crc", hex(*row.crc, 8)}};
        if (i < labels.size() && !labels[i].empty())
        {
            item["reasy_name"] = labels[i];
        }
        instances.push_back(std::move(item));
    }
    for (const auto& obj : d.objects)
    {
        Json components = Json::array();
        for (std::size_t j = 1; j <= obj.component_count; ++j)
        {
            const auto slot = obj.id + j;
            components.push_back({{"slot", slot}, {"instance", rsz.object_table[slot]}});
        }
        report["game_objects"].push_back({
            {"guid_bytes", obj.guid}, {"id", obj.id}, {"parent_id", obj.parent},
            {"instance", rsz.object_table[obj.id]}, {"unknown", obj.unknown},
            {"prefab_id", obj.prefab}, {"components", std::move(components)}
        });
    }
    for (const auto& folder : d.folders)
    {
        report["folders"].push_back({{"id", folder.id}, {"parent_id", folder.parent},
                                     {"instance", rsz.object_table[folder.id]}});
    }
    for (const auto& path : d.resources)
    {
        report["resources"].push_back(path_info(path));
    }
    for (const auto& row : d.prefabs)
    {
        report["prefabs"].push_back({{"path", path_info(row.path)}, {"parent_id", row.parent}});
    }
    for (const auto& row : d.userdata)
    {
        report["userdata"].push_back({{"path", path_info(row.path)}, {"hash", hex(row.hash, 8)},
                                      {"crc", hex(row.crc, 8)}});
    }
    for (const auto& row : d.external)
    {
        report["rsz"]["external_userdata"].push_back({
            {"instance", row.instance}, {"hash", hex(row.hash, 8)}, {"path", path_info(row.path)}
        });
    }
    if ((fields || graph) && report.at("catalog").at("status") == "non-rt-candidate")
    {
        if (registry.empty())
        {
            throw std::runtime_error("No verified non-RT REasy registry for field decoding.");
        }
        add_scene_fields(report, d, registry, fields, graph);
    }
    return report;
}

int handle_scene_command(int argc, char* argv[])
{
    if (argc < 6 || std::string_view(argv[2]) != "inspect" ||
        std::string_view(argv[3]).starts_with("--"))
    {
        return usage();
    }
    std::optional<Path> catalog;
    bool bundled = false;
    bool fields = false;
    bool graph = false;
    bool profile = false;
    bool json = false;
    for (int i = 4; i < argc; ++i)
    {
        const std::string_view arg = argv[i];
        if (arg == "--profile" && !profile && i + 1 < argc &&
            std::string_view(argv[++i]) == "re3-legacy")
        {
            profile = true;
        }
        else if (arg == "--bundled" && !bundled && !catalog)
        {
            bundled = true;
        }
        else if (arg == "--fields" && !fields && !catalog)
        {
            fields = true;
        }
        else if (arg == "--graph" && !graph && !catalog)
        {
            graph = true;
        }
        else if (arg == "--catalog" && !catalog && !bundled && !fields && !graph && i + 1 < argc &&
                 argv[i + 1][0] && !std::string_view(argv[i + 1]).starts_with("--"))
        {
            catalog = Path(argv[++i]);
        }
        else if (arg == "--json" && !json)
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
    try
    {
        const auto bytes = user_io::read_file(argv[3], scene::Re3SceneReader::max_file_bytes);
        const auto report = inspect_scene_bytes(bytes, catalog, bundled, fields, graph);
        if (report.contains("error"))
        {
            std::cerr << report.dump() << '\n';
            return 1;
        }
        std::cout << report.dump(2) << '\n';
        return (catalog || bundled || fields || graph) && report.at("catalog").at("status") != "non-rt-candidate" ? 3 : 0;
    }
    catch (const std::exception& e)
    {
        const Json error = {{"error", {{"code", "input"}, {"section", "file-or-catalog"},
                                       {"file_offset", nullptr}, {"message", e.what()}}}};
        std::cerr << error.dump(-1, ' ', false, Json::error_handler_t::replace) << '\n';
        return 1;
    }
}
} // namespace reclone::cli
