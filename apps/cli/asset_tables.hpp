#pragma once

#include <filesystem>
#include <span>
#include <cstddef>
#include <cstdint>
#include <string>
#include <nlohmann/json_fwd.hpp>

namespace reclone::cli
{
const nlohmann::json& asset_catalog();
nlohmann::json identify_asset(const std::filesystem::path& root, const std::string& kind,
                              std::uint32_t version, std::span<const std::byte> prefix,
                              std::uintmax_t file_size);
void add_render_tables(nlohmann::json& report, const std::filesystem::path& root,
                       const std::string& game, const std::string& pass,
                       const std::string& texture, const std::string& rgb);
int handle_asset_tables(int argc, char* argv[]);
} // namespace reclone::cli
