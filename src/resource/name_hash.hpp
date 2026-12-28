#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reclone::resource::detail
{
// MurmurHash3 x86_32. The two resource formats differ in their byte stream.
inline std::uint32_t mix_name_word(std::uint32_t k)
{
    return std::rotl(k * 0xcc9e2d51u, 15) * 0x1b873593u;
}

inline std::uint32_t finish_name_hash(std::uint32_t h, std::size_t length)
{
    h ^= static_cast<std::uint32_t>(length);
    h = (h ^ (h >> 16)) * 0x85ebca6bu;
    h = (h ^ (h >> 13)) * 0xc2b2ae35u;
    return h ^ (h >> 16);
}

// MMTR metadata uses exact ASCII bytes without a terminator.
inline std::uint32_t hash_ascii(std::string_view key)
{
    std::uint32_t h = 0xffffffffu;
    std::uint32_t word = 0;
    unsigned shift = 0;
    for (char c : key)
    {
        word |= static_cast<std::uint32_t>(static_cast<unsigned char>(c)) << shift;
        shift += 8;
        if (shift == 32)
        {
            h = std::rotl(h ^ mix_name_word(word), 13) * 5 + 0xe6546b64u;
            word = 0;
            shift = 0;
        }
    }
    if (shift) h ^= mix_name_word(word);
    return finish_name_hash(h, key.size());
}

// ASCII characters encoded as UTF-16LE. Two characters form one
// little-endian word. The only possible tail is 2 bytes.
inline std::uint32_t hash_ascii_utf16le(std::string_view key, bool upper)
{
    auto unit = [upper](char c) -> std::uint32_t {
        return upper && c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
    };
    std::uint32_t h = 0xffffffffu;
    std::size_t i = 0;
    for (; i + 1 < key.size(); i += 2)
    {
        h ^= mix_name_word(unit(key[i]) | (unit(key[i + 1]) << 16));
        h = std::rotl(h, 13) * 5 + 0xe6546b64u;
    }
    if (i < key.size()) h ^= mix_name_word(unit(key[i]));
    return finish_name_hash(h, 2 * key.size());
}
} // namespace reclone::resource::detail
