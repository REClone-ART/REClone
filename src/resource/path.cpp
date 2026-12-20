#include "reclone/resource/path.hpp"
#include "reclone/resource/format_versions.hpp"
#include "name_hash.hpp"

#include <stdexcept>

namespace reclone::resource
{
namespace
{
constexpr std::size_t max_key_bytes = 1024;

// Only classify an explicit physical spelling. These never create candidates.
constexpr std::string_view qualified_suffixes[] = {
#include "re3_qualified.inc"
};

std::string version_for(std::string_view suffix)
{
    const auto version = format_version("re3", suffix.substr(1));
    return version ? "." + std::to_string(*version) : std::string{};
}

[[noreturn]] void invalid()
{
    throw std::invalid_argument("Expected a relative ASCII path under the selected native root.");
}
} // namespace

std::string normalize_path(std::string_view path, PathRoot root)
{
    const auto prefix = native_prefix(root);
    if (path.empty() || path.size() > max_key_bytes || path.front() == '/' || path.front() == '\\')
    {
        invalid();
    }
    std::string key;
    for (char c : path)
    {
        if (c == '\\' || c == '/')
        {
            if (key.back() != '/')
            {
                key += '/';
            }
            continue;
        }
        if (c < 32 || c > 126 || c == ':' || c == '*' || c == '?' || c == '"' ||
            c == '<' || c == '>' || c == '|')
        {
            invalid();
        }
        key += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    if (key.back() == '/' || key == "natives" ||
        (key.starts_with("natives/") && !key.starts_with(prefix)))
    {
        invalid();
    }
    for (std::size_t i = 0; i < key.size();)
    {
        const auto end = key.find('/', i);
        const auto part = std::string_view(key).substr(i, end - i);
        if ((i == 0 && part.front() == ' ') || part.back() == ' ' || part.back() == '.')
        {
            invalid();
        }
        if (end == std::string::npos)
        {
            break;
        }
        i = end + 1;
    }
    if (!key.starts_with(prefix))
    {
        key.insert(0, prefix);
    }
    if (key.size() > max_key_bytes)
    {
        invalid();
    }
    return key;
}

std::uint64_t path_hash(std::string_view path, PathRoot root)
{
    const auto key = normalize_path(path, root);
    return (static_cast<std::uint64_t>(detail::hash_ascii_utf16le(key, true)) << 32) |
           detail::hash_ascii_utf16le(key, false);
}

std::string re3_dependency_key(std::string_view path)
{
    auto key = normalize_path(path);
    const auto dot = key.rfind('.');
    if (dot != std::string::npos)
    {
        const auto version = version_for(std::string_view(key).substr(dot));
        if (!version.empty())
        {
            if (key.size() + version.size() > max_key_bytes)
            {
                invalid();
            }
            key += version;
        }
    }
    return key;
}

std::string re3_suffix(std::string_view path)
{
    const auto key = normalize_path(path);
    const auto dot = key.rfind('.');
    if (dot == std::string::npos)
    {
        return {};
    }
    if (key.back() < '0' || key.back() > '9')
    {
        for (const auto suffix : qualified_suffixes)
        {
            if (key.ends_with(suffix))
            {
                return std::string(suffix.substr(1));
            }
        }
        return {};
    }
    const auto type = key.rfind('.', dot - 1);
    if (type != std::string::npos &&
        version_for(std::string_view(key).substr(type, dot - type)) == std::string_view(key).substr(dot))
    {
        return key.substr(type + 1);
    }
    return {};
}
} // namespace reclone::resource
