#pragma once

#include "reclone/render/mdf2.hpp"
#include "reclone/render/mmtrs.hpp"
#include "reclone/render/sf6_dxil.hpp"
#include "reclone/resource/catalog.hpp"

#include <nlohmann/json_fwd.hpp>
#include <filesystem>
#include <memory>
#include <optional>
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

struct TraceSelection
{
    std::size_t target, program;
    render::Sf6TraceOptions options{};
};

struct InspectedMaster
{
    resource::Sf6MasterMaterial document;
    std::shared_ptr<const resource::Bytes> bytes;
};

// Consume the optional trace suffix, leaving the material arguments intact.
std::optional<TraceSelection> trace_selection(int& argc, char* argv[]);
nlohmann::json comparison(const render::Sf6Comparison& report, const InspectedMaster& master,
                          std::optional<TraceSelection> trace);

// Count a shared file once, but charge its declarations for each comparison.
class InspectionBudget
{
public:
    InspectedMaster read(resource::Catalog& catalog, const std::string& key,
                         const render::Mdf2MaterialRecord& row, std::size_t comparisons);

private:
    std::size_t bytes_left = 128u << 20;
    std::size_t records_left = 65536;
};
} // namespace reclone::cli::sf6
