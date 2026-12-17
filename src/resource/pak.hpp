#pragma once

#include "reclone/resource/catalog.hpp"

#include <fstream>

namespace reclone::resource::detail
{
inline constexpr std::size_t max_entries = 500000;

void checkpoint(std::stop_token stop);

std::uint32_t index_pak(std::ifstream& file, std::uint64_t length, std::size_t mount,
                        std::vector<Entry>& entries, std::stop_token stop);

Bytes read_entry(std::ifstream& file, const Entry& entry, const Options& options);
} // namespace reclone::resource::detail
