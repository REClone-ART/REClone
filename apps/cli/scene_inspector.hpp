#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

#include <nlohmann/json_fwd.hpp>

namespace reclone::cli
{
nlohmann::json inspect_scene_bytes(
    std::span<const std::uint8_t> bytes,
    const std::optional<std::filesystem::path>& catalog = std::nullopt,
    bool bundled = false, bool fields = false, bool graph = false);
int handle_scene_command(int argc, char* argv[]);
} // namespace reclone::cli
