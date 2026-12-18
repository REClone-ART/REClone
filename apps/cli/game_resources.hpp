#pragma once

#include <filesystem>
#include <string>
#include <nlohmann/json_fwd.hpp>

namespace reclone::cli
{
const nlohmann::json& game_catalog();
std::string read_offline_table(const std::filesystem::path& root, const std::string& name,
                               const nlohmann::json& catalog);
int handle_game_resources(int argc, char* argv[]);
} // namespace reclone::cli
