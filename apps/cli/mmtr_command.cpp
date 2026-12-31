#include "asset_io.hpp"
#include "sf6_material_io.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace reclone::cli
{
namespace
{
namespace fs = std::filesystem;
using Json = nlohmann::json;

Json blocks(std::span<const resource::Sf6Block> items)
{
    Json result = Json::array();
    for (const auto& block : items)
    {
        if (block.size)
            result.push_back({{"offset", block.offset}, {"size", block.size}, {"cache_key", block.cache_key}});
        else result.push_back(nullptr);
    }
    return result;
}

Json describe(const resource::Sf6Program& program)
{
    constexpr std::string_view kinds[]{"constant_buffer", "sampler", "shader_resource", "unordered_access"};
    Json declarations = Json::array();
    for (const auto& item : program.declarations)
    {
        Json info = {{"kind", kinds[static_cast<unsigned>(item.kind)]}, {"name", item.name},
            {"name_hash", item.name_hash}, {"name_offset", item.name_offset}, {"type", item.type},
            {"slots", item.slots}, {"stage_mask", item.stage_mask},
            {"metadata_offset", item.metadata_offset}, {"binding_offset", item.binding_offset}};
        if (item.kind == resource::Sf6ResourceKind::ConstantBuffer)
        {
            info["byte_size"] = item.byte_size;
            info["variables_offset"] = item.variables_offset;
            auto& variables = info["variables"] = Json::array();
            for (const auto& field : item.variables)
                variables.push_back({{"name", field.name}, {"name_hash", field.name_hash},
                    {"offset", field.offset}, {"name_offset", field.name_offset},
                    {"byte_offset", field.byte_offset}, {"byte_size", field.byte_size}, {"raw_size", field.raw_size}});
        }
        declarations.push_back(std::move(info));
    }
    return {{"offset", program.offset}, {"name", program.name}, {"name_offset", program.name_offset},
            {"stage_counts", program.stage_counts}, {"stage_bindings", program.stage_bindings},
            {"topology", program.topology}, {"requirements", program.requirements},
            {"group_size", program.group_size}, {"compact_offset", program.compact_offset},
            {"compact", program.compact}, {"states", blocks(program.states)}, {"payloads", blocks(program.payloads)},
            {"declarations", std::move(declarations)}};
}

void describe_master(Json& result, const resource::Sf6MasterMaterial& doc)
{
    result["suffix"] = doc.suffix;
    result["size"] = doc.size;
    result["shader_offset"] = doc.shader_offset;
    auto& targets = result["targets"] = Json::array();
    for (const auto& programs : doc.targets)
    {
        auto& target = targets.emplace_back(Json::array());
        for (const auto& program : programs) target.push_back(describe(program));
    }
}

void compare_direct(Json& result, const fs::path& root, const fs::path& material_path,
                    std::size_t row, const char* explicit_member, std::optional<sf6::TraceSelection> trace)
{
    const auto file = sf6::read_material(material_path);
    render::validate_sf6_direct_material(file, row);
    const auto& material = file.materials[row];
    const auto& layout = file.rows[row];
    const auto& candidates = file.key_candidates.at(material.master);
    resource::Catalog catalog({{resource::Source::Stm, root}});
    const auto available = sf6::available_keys(catalog, candidates);
    result["material"] = {{"mdf_index", row}, {"name", material.name}, {"master", material.master},
                          {"value_size", layout.value_size}, {"bake_count", layout.shader_fields()->bake_count}};
    result["candidates"] = candidates;
    result["available"] = available;

    // Never use revision order to break a tie or open an unrelated member.
    if (!explicit_member && available.size() != 1)
    {
        if (trace) throw std::runtime_error("Select one mounted SF6 member for --trace-ps.");
        result["inspection"] = available.empty() ? "missing" : "ambiguous";
        return;
    }
    const auto key = explicit_member ? sf6::mounted_key(catalog, root, explicit_member) : available.front();
    if (std::find(available.begin(), available.end(), key) == available.end())
        throw std::runtime_error("Expected a mounted MMTR candidate for the selected direct material.");
    sf6::InspectionBudget budget;
    const auto master = budget.read(catalog, key, layout, 1);
    const auto report = render::compare_sf6_direct(file, row, master.document, key);
    result["comparison"] = sf6::comparison(report, master, trace);
    result["inspection"] = "compared";
    result["selected"] = key;
    describe_master(result, master.document);
}
} // namespace

int handle_mmtr(int argc, char* argv[])
{
    const auto trace = sf6::trace_selection(argc, argv);
    const bool standalone = argc == 6;
    const int flag = argc == 11 ? 3 : 4;
    if ((!standalone && argc != 11 && argc != 12) ||
        std::string_view(argv[flag]) != "--profile" || std::string_view(argv[flag + 1]) != "sf6-reasy" ||
        (!standalone && (std::string_view(argv[flag + 2]) != "--stm" ||
                         std::string_view(argv[flag + 4]) != "--material" ||
                         std::string_view(argv[flag + 6]) != "--row")))
    {
        std::cerr << "Usage: reclone asset mmtr MEMBER --profile sf6-reasy\n"
                     "       reclone asset mmtr [MEMBER] --profile sf6-reasy --stm DIR --material MDF --row N "
                     "[--trace-ps TARGET PROGRAM [--trace-sampler-heap] [--trace-resource-heap]]\n";
        return 2;
    }
    Json result = {{"profile", "sf6-reasy"}};
    if (standalone)
    {
        const fs::path path(argv[3]);
        const auto version = sf6::suffix(path.filename().string(), ".mmtr.");
        if (!fs::is_regular_file(fs::symlink_status(path)))
            throw std::runtime_error("Expected a regular SF6 MMTR file.");
        const auto bytes = user_io::read_file(path, resource::sf6_mmtr_limit);
        describe_master(result, resource::inspect_sf6_mmtr(std::as_bytes(std::span(bytes)), version));
    }
    else
        compare_direct(result, argv[flag + 3], argv[flag + 5], asset_index(argv[flag + 7]),
                       flag == 4 ? argv[3] : nullptr, trace);
    if (!(std::cout << result.dump(2) << '\n' << std::flush))
        throw std::runtime_error("Cannot write the MMTR report.");
    return 0;
}
} // namespace reclone::cli
