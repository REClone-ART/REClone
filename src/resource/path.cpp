#include "reclone/resource/path.hpp"

#include <algorithm>
#include <bit>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
constexpr std::size_t max_key_bytes = 1024;

// REE-Lib-Resources, MIT (see resources/format_profiles/LICENSE). These are
// candidates only. Do not select platform, locale, streaming siblings or RT.
constexpr std::pair<std::string_view, std::string_view> versions[] = {
#include "re3_versions.inc"
};
static_assert(std::ranges::is_sorted(versions));

// Only classify an explicit physical spelling. These never create candidates.
constexpr std::string_view qualified_suffixes[] = {
#include "re3_qualified.inc"
};

std::string_view version_for(std::string_view suffix)
{
    const auto it = std::lower_bound(std::begin(versions), std::end(versions), suffix,
        [](const auto& entry, std::string_view key) { return entry.first < key; });
    return it != std::end(versions) && it->first == suffix ? it->second : std::string_view{};
}

[[noreturn]] void invalid()
{
    throw std::invalid_argument("Expected a relative ASCII path under the selected native root.");
}

// MurmurHash3 x86_32 of ASCII characters encoded as UTF-16LE. Two
// characters form one little-endian word. The only possible tail is 2 bytes.
std::uint32_t hash_case(std::string_view key, bool upper)
{
    auto unit = [upper](char c) -> std::uint32_t {
        return upper && c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
    };
    auto mix = [](std::uint32_t k) {
        return std::rotl(k * 0xcc9e2d51u, 15) * 0x1b873593u;
    };
    std::uint32_t h = 0xffffffffu;
    std::size_t i = 0;
    for (; i + 1 < key.size(); i += 2)
    {
        h ^= mix(unit(key[i]) | (unit(key[i + 1]) << 16));
        h = std::rotl(h, 13) * 5 + 0xe6546b64u;
    }
    if (i < key.size())
    {
        h ^= mix(unit(key[i]));
    }
    h ^= static_cast<std::uint32_t>(2 * key.size());
    h = (h ^ (h >> 16)) * 0x85ebca6bu;
    h = (h ^ (h >> 13)) * 0xc2b2ae35u;
    return h ^ (h >> 16);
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
    return (static_cast<std::uint64_t>(hash_case(key, true)) << 32) | hash_case(key, false);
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
