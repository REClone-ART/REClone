#include "asset_io.hpp"
#include "reclone/resource/sf6_mmtr.hpp"

#include <nlohmann/json.hpp>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace reclone::cli
{
namespace
{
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
} // namespace

std::uint32_t sf6_suffix(std::string_view name, std::string_view extension)
{
    const auto at = name.rfind(extension);
    if (at == std::string_view::npos || !at || name[at-1] == '/')
        throw std::runtime_error("Expected a versioned SF6 material resource.");
    const auto digits = name.substr(at + extension.size());
    const auto version = asset_index(digits);
    if (digits.front() == '0' || !resource::sf6_mmtr_version(version))
        throw std::runtime_error("Expected SF6 revision 221102761 or 250109895.");
    return version;
}

int handle_mmtr(int argc, char* argv[])
{
    if (argc != 6 || std::string_view(argv[4]) != "--profile" || std::string_view(argv[5]) != "sf6-reasy")
    {
        std::cerr << "Usage: reclone asset mmtr MEMBER --profile sf6-reasy\n";
        return 2;
    }
    const std::filesystem::path path(argv[3]);
    const auto suffix = sf6_suffix(path.filename().string(), ".mmtr.");
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path)))
        throw std::runtime_error("Expected a regular SF6 MMTR file.");
    const auto bytes = user_io::read_file(path, resource::sf6_mmtr_limit);
    const auto doc = resource::inspect_sf6_mmtr(std::as_bytes(std::span(bytes)), suffix);
    Json result = {{"profile", argv[5]}, {"suffix", suffix}, {"size", doc.size},
                   {"shader_offset", doc.shader_offset}, {"targets", Json::array()}};
    for (const auto& programs : doc.targets)
    {
        auto& target = result["targets"].emplace_back(Json::array());
        for (const auto& program : programs) target.push_back(describe(program));
    }
    if (!(std::cout << result.dump(2) << '\n' << std::flush))
        throw std::runtime_error("Cannot write the MMTR report.");
    return 0;
}
} // namespace reclone::cli
