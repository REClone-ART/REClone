#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "reclone/rsz/schema/schema_registry.hpp"
#include "reclone/user/re3_user_reader.hpp"

namespace reclone::user
{

struct RankObservation
{
    std::size_t instance;
    std::size_t ordinal;
    std::optional<std::uint32_t> element;
    std::string name;
    std::string kind;
    std::string target_type;
    std::size_t payload_offset;
    std::size_t gap_before;
    std::uint32_t size;
    std::uint32_t alignment;
    std::uint32_t bits;
    std::variant<float, std::int32_t, bool, std::uint32_t> value;
};

struct RankTrace
{
    std::size_t field_count = 0;
    std::size_t arrays = 0;
    std::size_t references = 0;
    std::size_t gap_bytes = 0;
    std::vector<RankObservation> rows;
};

// Precondition: use a successful Re3UserReader result and the verified
// full REasy RE3 non-RT registry. CRC checks cannot authenticate field names.
// Throws std::runtime_error on unsupported layouts or invalid field streams.
// No partially decoded trace escapes on failure.
[[nodiscard]] RankTrace observe_rank_fields(
    const Re3UserDocument& document,
    const rsz::schema::SchemaRegistry& registry
);

} // namespace reclone::user
