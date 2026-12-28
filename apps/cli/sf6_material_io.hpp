#pragma once

#include "reclone/render/mdf2.hpp"
#include "reclone/render/mmtrs.hpp"
#include "reclone/resource/catalog.hpp"

#include <nlohmann/json_fwd.hpp>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::cli::sf6
{
std::uint32_t suffix(std::string_view name, std::string_view extension);
std::string mounted_key(const resource::Catalog& catalog, const std::filesystem::path& root,
                        const std::filesystem::path& file);
std::vector<std::string> available_keys(const resource::Catalog& catalog, std::span<const std::string> candidates);
render::Mdf2Inspection read_material(const std::filesystem::path& path);
nlohmann::json comparison(const render::Sf6Comparison& report);

// Count a shared file once, but charge its declarations for each comparison.
class InspectionBudget
{
public:
    resource::Sf6MasterMaterial read(resource::Catalog& catalog, const std::string& key,
                                     const render::Mdf2MaterialRecord& row, std::size_t comparisons);

private:
    std::size_t bytes_left = 128u << 20;
    std::size_t records_left = 65536;
};
} // namespace reclone::cli::sf6
