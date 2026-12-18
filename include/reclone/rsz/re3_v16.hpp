#pragma once

#include "reclone/rsz/rsz_reader.hpp"

namespace reclone::rsz
{
// Pass only the declared embedded span. Both supported RE3 containers
// use the same null record, non-null object slots and external UserData.
inline constexpr std::uint32_t re3_table_limit = 65536;
inline constexpr std::size_t re3_file_limit = 64u * 1024u * 1024u;

[[nodiscard]] RszReadResult read_re3_v16(std::span<const std::uint8_t> bytes);
} // namespace reclone::rsz
