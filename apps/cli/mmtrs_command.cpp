#include "asset_io.hpp"
#include "offline_data.hpp"
#include "sf6_material_io.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>

namespace reclone::cli
{
namespace
{
namespace fs = std::filesystem;
using Json = nlohmann::json;
constexpr auto profile = resource::Mdf2Profile::Sf6Reasy;
constexpr std::size_t limit = 16u << 20;

// Report all exact candidates. Directory presence is independent of
// dictionary membership and says nothing about the member's payload.
void availability(Json& result, const render::MmtrsFamily& family, const resource::Catalog& catalog)
{
    auto missing = Json::array();
    auto ambiguous = Json::array();
    for (std::size_t i = 0; i < family.members.size(); ++i)
    {
        auto available = sf6::available_keys(catalog, family.members[i].candidates);
        if (available.empty()) missing.push_back(i);
        if (available.size() > 1) ambiguous.push_back(i);
        result["members"][i]["available"] = std::move(available);
    }
    result["missing_levels"] = std::move(missing);
    result["ambiguous_levels"] = std::move(ambiguous);
}

render::Mdf2Inspection compare_material(Json& result, const render::MmtrsFamily& family, const std::string& key,
                                        const fs::path& path, std::size_t row)
{
    auto file = sf6::read_material(path);
    render::validate_mmtrs_material(family, key, file, row);
    const auto& material = file.materials[row];
    result["material"] = {{"mdf_index", row}, {"name", material.name}, {"master", material.master}};
    const auto& redirects = file.rows[row].sf6->lod_redirects;
    for (std::size_t i = 0; i < redirects.size(); ++i)
    {
        auto& member = result["members"][i];
        member["texture_indices"] = redirects[i].texture_indices;
        member["gpbf_indices"] = redirects[i].gpbf_indices;
    }
    return file;
}

// Group repeated paths before reading any document. Never guess which
// revision to open and never turn a serialized string into a host path.
void inspect_members(Json& result, resource::Catalog& catalog, const render::MmtrsFamily& family,
                     const std::string& key, const render::Mdf2Inspection& file, std::size_t row,
                     std::optional<std::pair<std::size_t, std::string>> choice,
                     std::optional<sf6::TraceSelection> trace)
{
    auto& members = result["members"];
    std::map<std::string, std::vector<std::size_t>> groups;
    if (choice)
    {
        const auto& [level, selected] = *choice;
        if (level >= members.size())
            throw std::runtime_error("SF6 MMTR level is outside this family.");
        const auto& available = members[level]["available"];
        if (std::find(available.begin(), available.end(), selected) == available.end())
            throw std::runtime_error("Expected a mounted MMTR candidate for the selected level.");
        groups[selected].push_back(level);
    }
    else
    {
        for (std::size_t level = 0; level < members.size(); ++level)
        {
            const auto& available = members[level]["available"];
            if (available.size() == 1) groups[available[0].get<std::string>()].push_back(level);
            else members[level]["inspection"] = available.empty() ? "missing" : "ambiguous";
        }
    }

    sf6::InspectionBudget budget;
    std::map<std::string, std::uint8_t> texture_types;
    const auto& layout = file.rows.at(row);
    for (const auto& [path, levels] : groups)
    {
        const auto master = budget.read(catalog, path, layout, levels.size());
        for (auto level : levels)
        {
            const auto report = render::compare_sf6_member(family, key, file, row, level, master.document, path);
            for (const auto& [name, type] : report.texture_name_srv_types)
                if (texture_types.try_emplace(name, type).first->second != type)
                    throw std::runtime_error("SF6 texture types differ across family levels.");
            auto& member = members[level];
            member["inspection"] = "compared";
            member["selected"] = path;
            member["comparison"] = sf6::comparison(report, master, trace);
        }
    }
}
} // namespace

int handle_mmtrs(int argc, char* argv[])
{
    const auto trace = sf6::trace_selection(argc, argv);
    if ((trace && argc != 16) || (argc != 6 && argc != 8 && argc != 12 && argc != 13 && argc != 16) ||
        std::string_view(argv[4]) != "--profile" ||
        std::string_view(argv[5]) != "sf6-reasy" || (argc >= 8 && std::string_view(argv[6]) != "--stm") ||
        (argc >= 12 && (std::string_view(argv[8]) != "--material" || std::string_view(argv[10]) != "--row")) ||
        (argc == 13 && std::string_view(argv[12]) != "--inspect-members") ||
        (argc == 16 && (std::string_view(argv[12]) != "--level" || std::string_view(argv[14]) != "--member")))
    {
        std::cerr << "Usage: reclone asset mmtrs FAMILY --profile sf6-reasy "
                     "[--stm DIR [--material MDF --row N [--inspect-members | --level L --member FILE "
                     "[--trace-ps TARGET PROGRAM [--trace-sampler-heap] [--trace-resource-heap]]]]]\n";
        return 2;
    }
    const fs::path path(argv[3]);
    const auto version = sf6::suffix(path.filename().string(), ".mmtrs.");
    if (!fs::is_regular_file(fs::symlink_status(path))) throw std::runtime_error("Expected a regular MMTRS file.");
    std::optional<resource::Catalog> catalog;
    std::string key;
    if (argc >= 8)
    {
        catalog.emplace(std::vector<resource::Mount>{{resource::Source::Stm, argv[7]}});
        key = sf6::mounted_key(*catalog, argv[7], path);
    }
    const auto data = user_io::read_file(path, limit);
    const auto family = render::inspect_mmtrs(std::as_bytes(std::span(data)), version, profile);
    Json result = {{"profile", argv[5]}, {"suffix", version}, {"size", family.size},
                   {"count", family.members.size()}, {"members", Json::array()}};
    std::set<std::string> paths;
    for (const auto& member : family.members)
    {
        auto& rows = result["members"];
        rows.push_back({{"level", rows.size()}, {"pointer_offset", member.pointer_offset},
                        {"path_offset", member.path_offset}, {"copy_offset", member.copy_offset},
                        {"path", member.path}, {"key", member.key}, {"candidates", member.candidates}});
        paths.insert(member.candidates.begin(), member.candidates.end());
    }
    if (catalog)
    {
        result["family_key"] = key;
        availability(result, family, *catalog);
        if (argc >= 12)
        {
            const auto row = asset_index(argv[11]);
            const auto file = compare_material(result, family, key, argv[9], row);
            std::optional<std::pair<std::size_t, std::string>> choice;
            if (argc == 16)
            {
                choice.emplace(asset_index(argv[13]), sf6::mounted_key(*catalog, argv[7], argv[15]));
            }
            if (argc > 12) inspect_members(result, *catalog, family, key, file, row, choice, trace);
        }
    }
    result["listed"] = listed_paths("sf6", paths);
    if (!(std::cout << result.dump(2) << '\n' << std::flush))
        throw std::runtime_error("Cannot write the MMTRS report.");
    return 0;
}
} // namespace reclone::cli
