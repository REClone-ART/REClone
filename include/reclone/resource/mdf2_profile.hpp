#pragma once

#include <cstdint>
#include <string_view>

namespace reclone::resource
{
// Neither the external suffix nor a successful parse establishes the game
// or writer. Legacy .10/.13 edits use the separate static layouts.
enum class Mdf2Profile
{
    Re8, Re2Rt, Re3Rt, Re7Rt, MhRiseSunbreak, Sf6Viewer, Sf6Reasy,
    Re7, Resistance, Ggr, Cas, MhRiseDemo, ReverseBeta, Reverse, MhRiseSunbreakDemo, Cas2,
    ExoprimalBeta, Exoprimal, GhostTrick, Re4, AjAat, Dd2Ccs, Dd2Old, Kunitsugami, Drdr,
    MhwsBeta, Mhws, O2, Mhst3, OnimushaWots50, OnimushaWots, Dd2, PragmataDemo, Pragmata,
    Re9, Re3Legacy, Re2Legacy, Dmc5Legacy,
};

struct Mdf2DependencyVersions
{
    std::uint32_t mmtr{}, tex{}, rtex{}, alternate_mmtr{};
};

struct Mdf2Route
{
    Mdf2Profile profile;
    std::uint32_t suffix;
    std::string_view name;      // Explicit public profile.
    std::string_view game;      // Game identifier. A demo may use different versions.
    std::string_view candidate; // Header identification only.

    std::uint32_t row_size = 80;
    std::string_view dictionary = name;
    Mdf2DependencyVersions dependencies{}; // Explicit packed profiles only.

    // The static material readers predate layout inspection. In particular,
    // Resistance also uses .13, but follows the packed profile conventions.
    [[nodiscard]] constexpr bool legacy_static() const noexcept
    {
        return profile == Mdf2Profile::Re2Legacy || profile == Mdf2Profile::Dmc5Legacy ||
               profile == Mdf2Profile::Re3Legacy;
    }

    [[nodiscard]] constexpr bool packed() const noexcept
    {
        return profile == Mdf2Profile::Sf6Reasy || dependencies.mmtr != 0;
    }

    [[nodiscard]] constexpr bool inspection_only() const noexcept
    {
        return profile == Mdf2Profile::Sf6Viewer || packed();
    }
};

inline constexpr Mdf2Route mdf2_routes[] = {
    {Mdf2Profile::Re8, 19, "re8", "re8", "RE8"},
    {Mdf2Profile::Re2Rt, 21, "re2-rt", "re2rt", "RE2RT"},
    {Mdf2Profile::Re3Rt, 21, "re3-rt", "re3rt", "RE3RT"},
    {Mdf2Profile::Re7Rt, 21, "re7-rt", "re7rt", "RE7RT"},
    {Mdf2Profile::MhRiseSunbreak, 23, "mhrise", "mhrise", "MHRise"},
    {Mdf2Profile::Sf6Viewer, 31, "sf6-viewer", "sf6", "SF6", 100, "sf6"},
    {Mdf2Profile::Sf6Reasy, 31, "sf6-reasy", "sf6", "SF6", 100, "sf6"},
    {Mdf2Profile::Re3Legacy, 13, "re3-legacy", "re3", "RE3", 64},
    {Mdf2Profile::Re2Legacy, 10, "re2-legacy", "re2", "RE2", 64},
    {Mdf2Profile::Dmc5Legacy, 10, "dmc5", "dmc5", "DMC5", 64},
};

// Explicit REasy layout controls, separate from suffix-only header
// identification. Even the record size can depend on the profile (.51).
// The list pins and version conflicts are in MDF2_PACKED_PROFILES.md.
inline constexpr Mdf2Route packed_mdf2_routes[] = {
    {Mdf2Profile::Re7, 6, "re7", "re7", {}, 72, "re7-legacy",
        {69, 8, 4}},
    {Mdf2Profile::Resistance, 13, "resistance", "reresistance", {}, 64, "reresistance",
        {1905100741, 190820018, 4}},
    {Mdf2Profile::Ggr, 16, "ggr", "ggr", {}, 64, "",
        {2003272996, 25, 5}},
    {Mdf2Profile::Cas, 19, "cas", "cas", {}, 80, "",
        {2101120001, 30, 5}},
    {Mdf2Profile::MhRiseDemo, 19, "mhrise-demo", "mhrise", {}, 80, "",
        {2109301553, 28, 5}},
    {Mdf2Profile::ReverseBeta, 19, "reverse-beta", "reverse", {}, 80, "",
        {2011178797, 30, 5}},
    {Mdf2Profile::Reverse, 20, "reverse", "reverse", {}, 80, "reverse",
        {2108110001, 31, 5}},
    {Mdf2Profile::MhRiseSunbreakDemo, 23, "mhrise-sunbreak-demo", "mhrise", {}, 80, "",
        {220222100, 34, 5}},
    {Mdf2Profile::Cas2, 24, "cas2", "cas2", {}, 80, "",
        {220128076, 34, 5}},
    {Mdf2Profile::ExoprimalBeta, 30, "exoprimal-beta", "exoprimal", {}, 80, "",
        {220325879, 35, 5}},
    {Mdf2Profile::Exoprimal, 31, "exoprimal", "exoprimal", {}, 100, "",
        {221007878, 40, 5}},
    {Mdf2Profile::GhostTrick, 31, "ghost-trick", "gtpd", {}, 100, "",
        {220624984, 35, 5}},
    {Mdf2Profile::Re4, 32, "re4", "re4", {}, 100, "re4",
        {221007879, 143221013, 5}},
    {Mdf2Profile::AjAat, 37, "aj-aat", "ajaat", {}, 100, "",
        {230612127, 719230324, 5}},
    {Mdf2Profile::Dd2Ccs, 40, "dd2-ccs", "dd2ccs", {}, 100, "",
        {230815080, 760230703, 5}},
    {Mdf2Profile::Dd2Old, 40, "dd2-old", "dd2old", {}, 100, "",
        {240112003, 760230703, 5, 240423143}},
    {Mdf2Profile::Kunitsugami, 40, "kunitsugami", "kunitsugami", {}, 100, "kunitsugami",
        {240312225, 231106777, 6}},
    {Mdf2Profile::Drdr, 40, "drdr", "drdr", {}, 100, "drdr",
        {240405143, 240606151, 6}},
    {Mdf2Profile::MhwsBeta, 45, "mhws-beta", "mhws", {}, 100, "",
        {240718143, 240701001, 6}},
    {Mdf2Profile::Mhws, 45, "mhws", "mhws", {}, 100, "mhws",
        {240906211, 241106027, 6, 250206176}},
    {Mdf2Profile::O2, 46, "o2", "o2", {}, 100, "o2",
        {240909130, 240701001, 6}},
    {Mdf2Profile::Mhst3, 49, "mhst3", "mhst3", {}, 100, "",
        {250905804, 251111100, 6}},
    {Mdf2Profile::OnimushaWots50, 50, "onimushawots-50", "onimushawots", {}, 100, "",
        {251112814, 251111100, 6, 260213795}},
    {Mdf2Profile::OnimushaWots, 51, "onimushawots", "onimushawots", {}, 104, "onimushawots",
        {260605155, 251111100, 6}},
    {Mdf2Profile::Dd2, 51, "dd2", "dd2", {}, 108, "dd2",
        {260511270, 251211553, 6}},
    {Mdf2Profile::PragmataDemo, 51, "pragmata-demo", "pragmata", {}, 108, "",
        {251112995, 250813143, 6}},
    {Mdf2Profile::Pragmata, 51, "pragmata", "pragmata", {}, 108, "pragmata",
        {251112995, 251111100, 6}},
    {Mdf2Profile::Re9, 51, "re9", "re9", {}, 108, "re9",
        {251112994, 250813143, 6}},
};

[[nodiscard]] constexpr const Mdf2Route* find_mdf2_route(std::string_view name) noexcept
{
    for (const auto& route : mdf2_routes)
        if (route.name == name) return &route;
    for (const auto& route : packed_mdf2_routes)
        if (route.name == name) return &route;
    return nullptr;
}

[[nodiscard]] constexpr const Mdf2Route* find_mdf2_route(Mdf2Profile profile) noexcept
{
    for (const auto& route : mdf2_routes)
        if (route.profile == profile) return &route;
    for (const auto& route : packed_mdf2_routes)
        if (route.profile == profile) return &route;
    return nullptr;
}

// Only for the original header-identification routes. Use the explicit
// route's row_size for packed material inspection.
[[nodiscard]] constexpr std::uint32_t mdf2_row_size(std::uint32_t suffix) noexcept
{
    for (const auto& route : mdf2_routes)
        if (route.suffix == suffix) return route.row_size;
    return 0;
}
} // namespace reclone::resource
