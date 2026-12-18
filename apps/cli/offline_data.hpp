#pragma once

#include "user_io.hpp"
#include <array>

namespace reclone::cli
{
std::filesystem::path offline_root();
std::array<user_io::Pin, 2> bundled_re3_pins();
std::string bundled_re3_names();
int handle_metadata_command(int argc, char* argv[]);
} // namespace reclone::cli
