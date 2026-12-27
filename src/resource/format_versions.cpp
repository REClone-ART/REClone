#include "reclone/resource/format_versions.hpp"

#include <algorithm>
#include <utility>

namespace reclone::resource
{
namespace
{
// REE-Lib-Resources, MIT. See resources/format_profiles/LICENSE and catalog.json.
constexpr FormatVersion versions[] = {
#include "format_versions.inc"
};

constexpr auto key(const FormatVersion& row)
{
    return std::pair{row.game, row.extension};
}
} // namespace

std::optional<std::uint32_t> FormatVersion::candidate() const noexcept
{
    if (global <= 0 || global_info != global || individual != individual_info ||
        (individual && *individual != global))
    {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(global);
}

std::span<const FormatVersion> format_versions() noexcept
{
    return versions;
}

const FormatVersion* find_format_version(std::string_view game, std::string_view extension) noexcept
{
    const auto rows = format_versions();
    const auto wanted = std::pair{game, extension};
    const auto it = std::ranges::lower_bound(rows, wanted, {}, key);
    return it != rows.end() && key(*it) == wanted ? &*it : nullptr;
}

std::optional<std::uint32_t> format_version(std::string_view game, std::string_view extension) noexcept
{
    const auto* row = find_format_version(game, extension);
    return row ? row->candidate() : std::nullopt;
}
} // namespace reclone::resource
