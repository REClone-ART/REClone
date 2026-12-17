#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "reclone/rsz/schema/schema_loader.hpp"

namespace reclone::cli::user_io
{
using rsz::schema::SchemaFormat;
using Path = std::filesystem::path;

struct Pin
{
    SchemaFormat format;
    std::string_view variant;
    std::string_view relative_path;
    std::string_view revision;
    std::string_view digest;
};

inline constexpr Pin pins[] = {
#include "re3_pins.inc"
};

const Pin& rank_pin();
rsz::schema::SchemaRegistry load_pin(const Path& path, const Pin& pin);
std::vector<std::uint8_t> read_file(const Path& path, std::size_t limit);
std::string hex(std::uint64_t value, int width = 0);
} // namespace reclone::cli::user_io
