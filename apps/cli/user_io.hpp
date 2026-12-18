#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <optional>
#include <span>
#include <nlohmann/json_fwd.hpp>
#include "reclone/rsz/rsz_document.hpp"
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
    bool alternate = false;
};

inline constexpr Pin pins[] = {
#include "re3_pins.inc"
};

nlohmann::json compare_catalog(const rsz::RszDocument& doc, const std::optional<Path>& catalog,
                                std::vector<std::string>* legacy_labels = nullptr,
                                std::span<const Pin> snapshots = pins,
                                rsz::schema::SchemaRegistry* legacy_schema = nullptr);
const Pin& rank_pin();
rsz::schema::SchemaRegistry load_pin(const Path& path, const Pin& pin);
std::vector<std::uint8_t> read_file(const Path& path, std::size_t limit);
std::string hex(std::uint64_t value, int width = 0);
} // namespace reclone::cli::user_io
