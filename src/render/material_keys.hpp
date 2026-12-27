#pragma once

#include "reclone/resource/format_versions.hpp"
#include "reclone/resource/path.hpp"

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::render::mdf2_detail
{
inline std::string versioned_key(const std::string& path, std::uint32_t version)
{
    auto key = path + "." + std::to_string(version);
    if (key.size() > resource::max_key_bytes)
        throw std::runtime_error("Versioned material resource key is too long.");
    return key;
}

// The SF6 tables describe two updates. The family suffix cannot select
// the revision of an unversioned member or texture reference.
inline std::vector<std::string> sf6_candidates(const std::string& key, std::string_view extension)
{
    const auto* row = resource::find_format_version("sf6", extension);
    if (!row || row->global <= 0 || row->global_info != row->global ||
        !row->individual || *row->individual <= 0 || row->individual != row->individual_info)
        throw std::runtime_error("Incomplete SF6 material resource versions.");
    std::vector<std::string> result;
    result.push_back(versioned_key(key, static_cast<std::uint32_t>(*row->individual)));
    if (row->global != *row->individual)
        result.push_back(versioned_key(key, static_cast<std::uint32_t>(row->global)));
    return result;
}
} // namespace reclone::render::mdf2_detail
