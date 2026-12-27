#pragma once

#include "user_io.hpp"
#include <array>
#include <set>

namespace reclone::cli
{
std::filesystem::path offline_root();
std::array<user_io::Pin, 2> bundled_re3_pins();
const nlohmann::json& ekey_catalog();
std::string bundled_names(const std::string& profile);
nlohmann::json listed_paths(const std::string& profile, const std::set<std::string>& paths);
int handle_metadata_command(int argc, char* argv[]);
} // namespace reclone::cli
