#include "asset_io.hpp"
#include "offline_data.hpp"
#include "reclone/render/mdf2.hpp"
#include "reclone/render/mmtrs.hpp"
#include "reclone/resource/catalog.hpp"

#include <nlohmann/json.hpp>
#include <filesystem>
#include <iostream>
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

std::uint32_t family_suffix(const fs::path& path)
{
    const auto name = path.filename().string();
    for (const auto version : {221102761u, 250109895u})
    {
        const auto ending = ".mmtrs." + std::to_string(version);
        if (name.size() > ending.size() && name.ends_with(ending)) return version;
    }
    throw std::runtime_error("Expected .mmtrs.221102761 or .mmtrs.250109895.");
}

std::string mounted_family(const resource::Catalog& catalog, const fs::path& root, const fs::path& file)
{
    const auto relative = fs::canonical(file).lexically_relative(fs::canonical(root));
    if (relative.empty() || *relative.begin() == "..")
        throw std::runtime_error("Expected the MMTRS file inside the STM directory.");
    const auto key = std::string(resource::native_prefix(resource::PathRoot::Stm)) + relative.generic_string();
    const auto match = catalog.resolve(key);
    if (!match.selected || !fs::equivalent(file, root / catalog.entries().at(*match.selected).spelling))
        throw std::runtime_error("Expected one exact mounted MMTRS key.");
    return match.key;
}

// Report all exact candidates. Directory presence is independent of
// dictionary membership and says nothing about the member's payload.
void availability(Json& result, const render::MmtrsFamily& family, const resource::Catalog& catalog)
{
    auto missing = Json::array();
    auto ambiguous = Json::array();
    for (std::size_t i = 0; i < family.members.size(); ++i)
    {
        auto available = Json::array();
        for (const auto& candidate : family.members[i].candidates)
        {
            const auto match = catalog.resolve(candidate);
            if (match.selected) available.push_back(candidate);
            else if (match.status != "missing")
                throw std::runtime_error("MMTR member key is not unique in the STM directory.");
        }
        if (available.empty()) missing.push_back(i);
        if (available.size() > 1) ambiguous.push_back(i);
        result["members"][i]["available"] = std::move(available);
    }
    result["missing_levels"] = std::move(missing);
    result["ambiguous_levels"] = std::move(ambiguous);
}

void compare_material(Json& result, const render::MmtrsFamily& family, const std::string& key,
                      const fs::path& path, std::size_t row)
{
    if (!path.filename().string().ends_with(".mdf2.31") || !fs::is_regular_file(fs::symlink_status(path)))
        throw std::runtime_error("Expected a regular .mdf2.31 file.");
    const auto bytes = user_io::read_file(path, limit);
    const auto file = render::inspect_mdf2(std::as_bytes(std::span(bytes)), 31, profile);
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
}
} // namespace

int handle_mmtrs(int argc, char* argv[])
{
    if ((argc != 6 && argc != 8 && argc != 12) || std::string_view(argv[4]) != "--profile" ||
        std::string_view(argv[5]) != "sf6-reasy" || (argc >= 8 && std::string_view(argv[6]) != "--stm") ||
        (argc == 12 && (std::string_view(argv[8]) != "--material" || std::string_view(argv[10]) != "--row")))
    {
        std::cerr << "Usage: reclone asset mmtrs FAMILY --profile sf6-reasy "
                     "[--stm DIR [--material MDF --row N]]\n";
        return 2;
    }
    const fs::path path(argv[3]);
    const auto version = family_suffix(path);
    if (!fs::is_regular_file(fs::symlink_status(path))) throw std::runtime_error("Expected a regular MMTRS file.");
    std::optional<resource::Catalog> catalog;
    std::string key;
    if (argc >= 8)
    {
        catalog.emplace(std::vector<resource::Mount>{{resource::Source::Stm, argv[7]}});
        key = mounted_family(*catalog, argv[7], path);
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
        if (argc == 12) compare_material(result, family, key, argv[9], asset_index(argv[11]));
    }
    result["listed"] = listed_paths("sf6", paths);
    std::cout << result.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
