#include "asset_command.hpp"
#include "offline_data.hpp"
#include "reclone/render/re2_static_model.hpp"

#include <nlohmann/json.hpp>
#include <filesystem>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;

std::vector<std::uint8_t> input(const std::filesystem::path& path, std::string_view suffix,
                                std::size_t limit)
{
    if (!path.filename().string().ends_with(suffix) ||
        !std::filesystem::is_regular_file(std::filesystem::symlink_status(path)))
        throw std::runtime_error("Expected a regular file ending in " + std::string(suffix));
    return user_io::read_file(path, limit);
}

Json report(const render::Re2StaticModel& model)
{
    Json draws = Json::array();
    for (const auto& draw : model.draws)
        draws.push_back({{"group", draw.group}, {"material_slot", draw.material_slot},
                         {"first_index", draw.first_index}, {"index_count", draw.index_count},
                         {"base_vertex", draw.base_vertex}, {"vertex_count", draw.vertex_count}});

    Json materials = Json::array();
    std::set<std::string> paths;
    for (const auto& material : model.materials)
    {
        paths.insert(material.master);
        for (const auto& item : material.textures) paths.insert(item.second);
        materials.push_back({{"mdf_index", material.mdf_index}, {"name", material.name},
                             {"master", material.master}, {"textures", material.textures},
                             {"properties", material.parameters}});
    }
    // Only consult the authenticated dictionary. Never open a path from the MDF.
    std::istringstream names(bundled_names("re2-legacy"));
    std::string line;
    Json listed = Json::object();
    for (const auto& key : paths) listed[key] = false;
    while (std::getline(names, line))
    {
        if (line.ends_with('\r')) line.pop_back();
        if (paths.contains(line)) listed[line] = true;
    }
    return {{"profile", "re2-legacy"}, {"vertices", model.positions.size()},
            {"triangles", model.indices.size() / 3}, {"minimum", model.minimum}, {"maximum", model.maximum},
            {"draws", std::move(draws)}, {"materials", std::move(materials)},
            {"listed", std::move(listed)}};
}
} // namespace

int handle_asset_command(int argc, char* argv[])
{
    if (argc != 8 || std::string_view(argv[2]) != "inspect" ||
        std::string_view(argv[4]) != "--material" || std::string_view(argv[6]) != "--profile" ||
        std::string_view(argv[7]) != "re2-legacy")
    {
        std::cerr << "Usage: reclone asset inspect <file.mesh.1808312334> --material <file.mdf2.10> --profile re2-legacy\n";
        return 2;
    }
    const auto mesh = input(argv[3], ".mesh.1808312334", 128u * 1024 * 1024);
    const auto mdf = input(argv[5], ".mdf2.10", 16u * 1024 * 1024);
    const auto model = render::read_re2_static_model(std::as_bytes(std::span(mesh)), std::as_bytes(std::span(mdf)));
    std::cout << report(model).dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
