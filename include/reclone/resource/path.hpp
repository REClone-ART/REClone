#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace reclone::resource
{
// RE3 STM logical keys are relative to natives/stm or include that prefix.
// Invalid, absolute and unrepresentable names throw std::invalid_argument.
[[nodiscard]] std::string normalize_path(std::string_view path);
[[nodiscard]] std::uint64_t path_hash(std::string_view path);

// One explicit profile. Only unversioned references with an observed
// suffix get a candidate. Physical lookup never substitutes versions.
[[nodiscard]] std::string re3_dependency_key(std::string_view path);

// Return a recognized on-disk suffix such as "user.2", or an empty string.
// The name alone cannot authenticate a file format or originating game.
[[nodiscard]] std::string re3_suffix(std::string_view path);
} // namespace reclone::resource
