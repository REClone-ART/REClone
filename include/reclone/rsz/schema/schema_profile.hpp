#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace reclone::rsz::schema
{

// Identifies a specific metadata source and revision.
//
// A profile is selected explicitly; it is not inferred
// from a filename or a game name.

enum class SchemaProfile : std::uint8_t
{
    Unspecified = 0,

    Re2LegacyReRsz56f45a8 = 1
};

// Expected provenance of a known schema profile.
//
// These values identify the source, but do not prove
// that a loaded file matches it.

struct SchemaProfileInfo
{
    std::string_view name;

    std::string_view game;

    std::string_view variant;

    std::string_view source;

    std::string_view filename;

    std::string_view revision;

    std::string_view sha256;
};

// Return the expected provenance associated with
// a specific schema profile.
//
// Unspecified and unsupported profiles do not
// provide verified source information.

[[nodiscard]]
constexpr std::optional<SchemaProfileInfo>
get_schema_profile_info(
    SchemaProfile profile
) noexcept
{
    switch (profile)
    {
        case SchemaProfile::Unspecified:
            return std::nullopt;

        case SchemaProfile::Re2LegacyReRsz56f45a8:
            return SchemaProfileInfo{
                "re2-legacy-re-rsz-56f45a8",

                "Resident Evil 2 Remake",

                "Non-ray-tracing",

                "alphazolam/RE_RSZ",

                "rszre2.json",

                "56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e",

                "62a7daea53b4a47636e024682c903583ba145b447a2ad96b02c51f1d7a4c96b1"
            };
    }

    return std::nullopt;
}

} // namespace reclone::rsz::schema
