#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

#include <nlohmann/json_fwd.hpp>

namespace reclone::cli
{
nlohmann::json inspect_user_bytes(
    std::span<const std::uint8_t> bytes,
    const std::optional<std::filesystem::path>& catalog,
    const std::optional<std::filesystem::path>& rank_schema
);
int handle_user_export(int argc, char* argv[]);
int handle_user_command(int argc, char* argv[]);
}
