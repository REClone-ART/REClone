#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "reclone/rsz/schema/schema_registry.hpp"

namespace reclone::user
{

// One observation from a particular authenticated source. No caller-supplied
// byte offset or width is accepted. Bits use the usual numeric hex order.
struct RankEdit
{
    std::size_t instance;
    std::size_t ordinal;
    std::optional<std::uint32_t> element;
    std::string name;
    std::string kind;
    std::uint32_t expected_bits;
    std::uint32_t replacement_bits;
};

struct RankExport
{
    std::vector<std::uint8_t> bytes;
    std::optional<std::size_t> file_offset;
    std::size_t changed_bytes = 0;
};

// Caller authenticates the source digest and pinned registry, and owns
// publication. Validates the input, reopens the candidate and checks the
// inverse in memory. Throws std::runtime_error without modifying the source.
[[nodiscard]] RankExport prepare_rank_export(
    std::span<const std::uint8_t> source,
    const rsz::schema::SchemaRegistry& registry,
    const std::optional<RankEdit>& edit = std::nullopt
);

} // namespace reclone::user
