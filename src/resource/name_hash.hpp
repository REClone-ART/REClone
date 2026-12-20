#pragma once

#include <bit>
#include <cstdint>
#include <string_view>

namespace reclone::resource::detail
{
// MurmurHash3 x86_32 of ASCII characters encoded as UTF-16LE. Two
// characters form one little-endian word. The only possible tail is 2 bytes.
inline std::uint32_t hash_ascii_utf16le(std::string_view key, bool upper)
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
} // namespace reclone::resource::detail
