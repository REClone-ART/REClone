#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace reclone::resource
{
enum class PathRoot { Stm, X64 };

// Includes the native root, separators and the physical version suffix.
inline constexpr std::size_t max_key_bytes = 1024;

[[nodiscard]] constexpr std::string_view native_prefix(PathRoot root)
{
    return root == PathRoot::X64 ? "natives/x64/" : "natives/stm/";
}

// Keys are relative to the selected root or include its full prefix.
// Invalid, absolute and unrepresentable names throw std::invalid_argument.
[[nodiscard]] std::string normalize_path(std::string_view path, PathRoot root = PathRoot::Stm);
[[nodiscard]] std::uint64_t path_hash(std::string_view path, PathRoot root = PathRoot::Stm);

// One explicit profile. Only unversioned references with an observed
// suffix get a candidate. Physical lookup never substitutes versions.
[[nodiscard]] std::string re3_dependency_key(std::string_view path);

// Return a recognized on-disk suffix such as "user.2", or an empty string.
// The name alone cannot authenticate a file format or originating game.
[[nodiscard]] std::string re3_suffix(std::string_view path);
} // namespace reclone::resource
