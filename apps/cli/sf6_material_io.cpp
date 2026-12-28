#include "sf6_material_io.hpp"
#include "asset_io.hpp"

#include <nlohmann/json.hpp>
#include <stdexcept>

namespace reclone::cli::sf6
{
namespace fs = std::filesystem;
using Json = nlohmann::json;

std::uint32_t suffix(std::string_view name, std::string_view extension)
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

std::string mounted_key(const resource::Catalog& catalog, const fs::path& root, const fs::path& file)
{
    if (!fs::is_regular_file(fs::symlink_status(file)))
        throw std::runtime_error("Expected a regular SF6 material resource.");
    const auto relative = fs::canonical(file).lexically_relative(fs::canonical(root));
    if (relative.empty() || *relative.begin() == "..")
        throw std::runtime_error("Expected a material resource inside the STM directory.");
    const auto key = std::string(resource::native_prefix(resource::PathRoot::Stm)) + relative.generic_string();
    const auto match = catalog.resolve(key);
    if (!match.selected || !fs::equivalent(file, root / catalog.entries().at(*match.selected).spelling))
        throw std::runtime_error("Expected one exact mounted material key.");
    return match.key;
}

std::vector<std::string> available_keys(const resource::Catalog& catalog, std::span<const std::string> candidates)
{
    std::vector<std::string> available;
    for (const auto& candidate : candidates)
    {
        const auto match = catalog.resolve(candidate);
        if (match.selected) available.push_back(candidate);
        else if (match.status != "missing")
            throw std::runtime_error("MMTR member key is not unique in the STM directory.");
    }
    return available;
}

render::Mdf2Inspection read_material(const fs::path& path)
{
    if (!path.filename().string().ends_with(".mdf2.31") || !fs::is_regular_file(fs::symlink_status(path)))
        throw std::runtime_error("Expected a regular .mdf2.31 file.");
    const auto bytes = user_io::read_file(path, 16u << 20);
    return render::inspect_mdf2(std::as_bytes(std::span(bytes)), 31, resource::Mdf2Profile::Sf6Reasy);
}

resource::Sf6MasterMaterial InspectionBudget::read(resource::Catalog& catalog, const std::string& key,
                                                  const render::Mdf2MaterialRecord& row, std::size_t comparisons)
{
    const auto index = catalog.resolve(key).selected;
    if (!index) throw std::runtime_error("Expected a unique mounted MMTR resource.");
    const auto length = catalog.entries().at(*index).size;
    if (length > resource::sf6_mmtr_limit || length > bytes_left)
        throw std::runtime_error("SF6 MMTR input budget exceeded.");
    bytes_left -= static_cast<std::size_t>(length);
    const auto bytes = catalog.read(*index);
    auto doc = resource::inspect_sf6_mmtr(std::as_bytes(std::span(*bytes)), suffix(key, ".mmtr."));

    // Both readers bound the number of records in a single document.
    std::size_t cost = row.properties.size() + row.textures.size() + row.gpbf.size();
    for (const auto& target : doc.targets)
        for (const auto& program : target)
        {
            cost += 1 + program.declarations.size();
            for (const auto& d : program.declarations) cost += d.variables.size();
        }
    if (cost && comparisons > records_left / cost)
        throw std::runtime_error("Too many SF6 MMTR comparison records.");
    records_left -= cost * comparisons;
    return doc;
}

namespace
{
std::string_view evidence(render::Sf6Match match)
{
    switch (match)
    {
    case render::Sf6Match::Exact: return "exact";
    case render::Sf6Match::CaseFolded: return "case_folded";
    case render::Sf6Match::Ambiguous: return "ambiguous";
    case render::Sf6Match::Unobserved: return "unobserved";
    }
    throw std::logic_error("Invalid SF6 comparison result.");
}

} // namespace

Json comparison(const render::Sf6Comparison& report)
{
    Json data = {{"allocation_size", report.allocation_size}, {"user_material", report.user_material},
                 {"parameter_size_checked", report.parameter_size_checked},
                 {"texture_name_srv_types", report.texture_name_srv_types},
                 {"descriptors", Json::array()}, {"parameters", Json::array()}, {"extra_parameters", Json::array()}};
    if (report.baked_offset) data["baked_offset"] = *report.baked_offset;
    for (const auto& d : report.descriptors)
    {
        Json item = {{"kind", d.gpu_buffer ? "gpu_buffer" : "texture"}, {"index", d.index}, {"name", d.name},
                     {"byte_offset", d.byte_offset}, {"match", evidence(d.match)}};
        if (d.type)
        {
            item["declared_name"] = d.declared_name;
            item["type"] = *d.type;
        }
        data["descriptors"].push_back(std::move(item));
    }
    for (const auto& p : report.parameters)
    {
        Json item = {{"name", p.name}, {"byte_offset", p.byte_offset}, {"byte_size", p.byte_size},
                     {"match", evidence(p.match)}};
        if (!p.declared_name.empty()) item["declared_name"] = p.declared_name;
        data["parameters"].push_back(std::move(item));
    }
    for (const auto& p : report.extra_parameters)
        data["extra_parameters"].push_back({{"name", p.name}, {"byte_offset", p.byte_offset},
                                            {"byte_size", p.byte_size}});
    return data;
}
} // namespace reclone::cli::sf6
