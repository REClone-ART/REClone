#pragma once

#include <cstdint>
#include <string_view>

namespace reclone::resource
{
// The supported 80-byte material records have two GPBF counts and a
// directory cursor. Legacy .10/.13 rows use the separate static layouts.
enum class Mdf2Profile { Re8, Re2Rt, Re3Rt, Re7Rt, MhRiseSunbreak };

struct Mdf2Route
{
    Mdf2Profile profile;
    std::uint32_t suffix;
    std::string_view name;      // Public profile and Ekey dictionary.
    std::string_view game;      // Version table for referenced assets.
    std::string_view candidate; // Header identification only.
};

inline constexpr Mdf2Route mdf2_routes[] = {
    {Mdf2Profile::Re8, 19, "re8", "re8", "RE8"},
    {Mdf2Profile::Re2Rt, 21, "re2-rt", "re2rt", "RE2RT"},
    {Mdf2Profile::Re3Rt, 21, "re3-rt", "re3rt", "RE3RT"},
    {Mdf2Profile::Re7Rt, 21, "re7-rt", "re7rt", "RE7RT"},
    {Mdf2Profile::MhRiseSunbreak, 23, "mhrise", "mhrise", "MHRise"},
};

[[nodiscard]] constexpr const Mdf2Route* find_mdf2_route(std::string_view name) noexcept
{
    for (const auto& route : mdf2_routes)
        if (route.name == name) return &route;
    return nullptr;
}

[[nodiscard]] constexpr std::uint32_t mdf2_row_size(std::uint32_t suffix) noexcept
{
    if (suffix == 10 || suffix == 13) return 64;
    for (const auto& route : mdf2_routes)
        if (route.suffix == suffix) return 80;
    return 0;
}
} // namespace reclone::resource
