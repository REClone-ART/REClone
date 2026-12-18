#pragma once

#include <cstdint>
#include <string>

namespace reclone::scene::detail
{
inline void append_utf8(std::string& value, std::uint32_t cp)
{
    if (cp < 0x80)
    {
        value.push_back(static_cast<char>(cp));
        return;
    }
    const unsigned tail = cp < 0x800 ? 1 : cp < 0x10000 ? 2 : 3;
    const unsigned lead = tail == 1 ? 0xc0 : tail == 2 ? 0xe0 : 0xf0;
    value.push_back(static_cast<char>(lead | (cp >> (6 * tail))));
    for (auto i = tail; i > 0; --i)
    {
        value.push_back(static_cast<char>(0x80 | ((cp >> (6 * (i - 1))) & 0x3f)));
    }
}

// Both path pools and counted field strings terminate with a UTF-16 zero.
// The caller enforces the container bounds and supplies a throwing diagnostic.
template<class ReadUnit, class Invalid>
std::string read_utf16_z(ReadUnit unit, Invalid invalid)
{
    std::string value;
    while (const auto high = unit())
    {
        if (high >= 0xd800 && high <= 0xdbff)
        {
            const auto low = unit();
            if (low < 0xdc00 || low > 0xdfff)
            {
                invalid("Invalid UTF-16 surrogate pair.");
            }
            append_utf8(value, 0x10000u + (high - 0xd800u) * 1024 + (low - 0xdc00u));
        }
        else if (high >= 0xdc00 && high <= 0xdfff)
        {
            invalid("Unexpected low surrogate.");
        }
        else
        {
            append_utf8(value, high);
        }
    }
    return value;
}
} // namespace reclone::scene::detail
