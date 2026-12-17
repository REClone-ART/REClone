#include "reclone/resource/path.hpp"

#include <bit>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
constexpr std::string_view prefix = "natives/stm/";

// REasy 51336e7, resources/data/lists/RE3_STM.list. These candidates
// do not select .stm, language variants, streaming siblings or RT.
constexpr std::pair<std::string_view, std::string_view> versions[] = {
    {".user", ".2"}, {".pfb", ".17"}, {".scn", ".20"}, {".mesh", ".1902042334"},
    {".tex", ".190820018"}, {".mdf2", ".13"}, {".rtex", ".4"}
};

[[noreturn]] void invalid()
{
    throw std::invalid_argument("Expected a relative ASCII RE3 STM resource path.");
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

std::string normalize_path(std::string_view path)
{
    if (path.empty() || path.size() > 1024 || path.front() == '/' || path.front() == '\\')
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
    if (key.size() > 1024)
    {
        invalid();
    }
    return key;
}

std::uint64_t path_hash(std::string_view path)
{
    const auto key = normalize_path(path);
    return (static_cast<std::uint64_t>(hash_case(key, true)) << 32) | hash_case(key, false);
}

std::string re3_dependency_key(std::string_view path)
{
    auto key = normalize_path(path);
    for (const auto& [suffix, version] : versions)
    {
        if (key.ends_with(suffix))
        {
            key += version;
            break;
        }
    }
    return normalize_path(key);
}

std::string re3_suffix(std::string_view path)
{
    const auto key = normalize_path(path);
    for (const auto& [type, version] : versions)
    {
        if (key.ends_with(version) &&
            std::string_view(key).substr(0, key.size() - version.size()).ends_with(type))
        {
            return std::string(type.substr(1)).append(version);
        }
    }
    return {};
}
} // namespace reclone::resource
