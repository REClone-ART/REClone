#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace reclone::resource
{
// Candidate names come from serializer profiles. Broader path and demo
// associations remain in the research registry. Neither identifies a build.
enum class TexLayout { Legacy, Inline, Stored, Shared };

struct TexProfile
{
    std::uint32_t version;
    TexLayout layout;
    bool aligned_rows;
    std::array<std::string_view, 3> candidates;

    [[nodiscard]] constexpr unsigned header_size() const
    {
        return layout == TexLayout::Legacy ? 32 : 40;
    }
};

// See docs/research/TEX_LAYOUT_REGISTRY.md. Keep historical registrations out
// until there is evidence for both the header and the payload directory.
inline constexpr TexProfile tex_profiles[] = {
    {8, TexLayout::Legacy, false, {"RE7"}},
    {10, TexLayout::Legacy, false, {"RE2"}},
    {11, TexLayout::Legacy, false, {"DMC5"}},
    {28, TexLayout::Inline, false, {"MHRise"}},
    {30, TexLayout::Inline, false, {"RE8"}},
    {34, TexLayout::Inline, false, {"RE2RT", "RE3RT"}},
    {35, TexLayout::Inline, false, {"RE7RT"}},
    {143221013, TexLayout::Inline, true, {"RE4"}},
    {143230113, TexLayout::Inline, true, {"SF6"}},
    {190820018, TexLayout::Legacy, false, {"RE3", "RE Resistance"}},
    {231106777, TexLayout::Inline, true, {"Kunitsu-Gami"}},
    {240606151, TexLayout::Inline, false, {"DRDR"}},
    {240701001, TexLayout::Inline, true, {"O2"}},
    {241101895, TexLayout::Inline, true, {"SF6"}},
    {241106027, TexLayout::Stored, true, {"MHWilds"}},
    {250813143, TexLayout::Stored, true, {"RE9"}},
    {251111100, TexLayout::Shared, true, {"MHST3", "Pragmata", "Onimusha WotS"}},
    {251211553, TexLayout::Inline, true, {"DD2"}},
    {760230703, TexLayout::Inline, false, {"DD2", "RE:Verse"}},
};

[[nodiscard]] inline const TexProfile& tex_profile(std::uint32_t version)
{
    for (const auto& entry : tex_profiles)
        if (entry.version == version) return entry;
    throw std::runtime_error("Unsupported TEX version.");
}
} // namespace reclone::resource
