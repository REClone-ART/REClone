#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reclone::resource
{
// REE-Lib-Resources keys, e.g. "re2" and "re2rt". The Versions and Info
// records can disagree even within one table. Preserve each original value.
struct FormatVersion
{
    std::string_view game;
    std::string_view extension;
    std::int32_t global;
    std::optional<std::int32_t> global_info;
    std::optional<std::int32_t> individual;
    std::optional<std::int32_t> individual_info;

    // A filename hint only. Never dispatch a binary reader on this alone.
    [[nodiscard]] std::optional<std::uint32_t> candidate() const noexcept;
};

[[nodiscard]] std::span<const FormatVersion> format_versions() noexcept;
// Inspect the underlying records, including conflicts. Null if absent.
[[nodiscard]] const FormatVersion* find_format_version(
    std::string_view game, std::string_view extension) noexcept;
[[nodiscard]] std::optional<std::uint32_t> format_version(
    std::string_view game, std::string_view extension) noexcept;
} // namespace reclone::resource
