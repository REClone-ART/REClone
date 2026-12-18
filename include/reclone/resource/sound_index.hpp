#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::resource
{
struct SoundEvent
{
    std::string bank;
    std::uint32_t id;
};

struct SoundIndexResult
{
    std::size_t bank_count = 0;
    std::size_t source_count = 0;
    std::size_t record_count = 0;
    bool found = false;
    std::vector<SoundEvent> events;
};

// Read a single authenticated schema-11 gzip index with a pinned output size.
// Source IDs select entries in source_events, not event IDs or bank names.
[[nodiscard]] SoundIndexResult inspect_sound_index(
    std::string_view compressed, std::size_t expected_size, std::string_view game,
    std::optional<std::uint32_t> source = std::nullopt);
} // namespace reclone::resource
