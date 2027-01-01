#include "reclone/render/re2_texture.hpp"
#include "reclone/render/tex_document.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;

void check(bool valid)
{
    if (!valid) throw std::logic_error("Unexpected legacy array result");
}

template<class Operation>
void reject(Operation operation)
{
    try { operation(); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Accepted an invalid legacy array");
}

// Two resident levels at 4x4 and 2x2 occupy one BC7 block each. The two
// companion-only levels use 16 and 4 blocks per image, respectively.
File fixture(unsigned version, unsigned images, bool high)
{
    File bytes;
    const auto word = [&](std::uint32_t value) {
        for (unsigned i = 0; i < 32; i += 8)
            bytes.push_back(static_cast<std::byte>((value >> i) & 255));
    };
    const unsigned mips = high ? 4 : 2;
    word(0x00584554);
    word(version);
    word(high ? 0x00100010 : 0x00040004);
    word(1u | (mips << 16) | (images << 24));
    word(98);
    word(0xffffffff);
    word(0);
    word((version == 10 ? 0u : 0x580u) | (high ? 0u : 1u));

    constexpr std::array<unsigned, 4> blocks{16, 4, 1, 1};
    constexpr std::array<unsigned, 4> pitches{64, 32, 16, 16};
    unsigned offset = 32 + 16 * images * mips;
    File body;
    for (unsigned image = 0; image < images; ++image)
        for (unsigned level = 4 - mips; level < 4; ++level)
        {
            word(offset);
            word(0);
            word(pitches[level]);
            word(16 * blocks[level]);
            for (unsigned block = 0; block < blocks[level]; ++block)
            {
                body.push_back(std::byte{64});
                body.push_back(static_cast<std::byte>(image));
                body.push_back(static_cast<std::byte>(level));
                body.insert(body.end(), 13, std::byte{});
            }
            offset += 16 * blocks[level];
        }
    bytes.insert(bytes.end(), body.begin(), body.end());
    return bytes;
}

void test_pair(unsigned version, unsigned images)
{
    auto low = fixture(version, images, false);
    auto high = fixture(version, images, true);
    const auto pair = inspect_legacy_tex_array_pair(low, high, version);
    check(pair.version == version && pair.images == images && pair.levels.size() == images * 2);
    check(pair.width == 4 && pair.companion_width == 16 && pair.mips == 2 && pair.companion_mips == 4);
    for (unsigned k = 0; k < pair.levels.size(); ++k)
    {
        const auto& row = pair.levels[k];
        check(row.image == k / 2 && row.mip == k % 2 && row.companion_mip == k % 2 + 2);
        check(row.offset == 32 + 32 * images + 16 * k && row.size == 16 && row.pitch == 16);
        check(row.companion_offset == 32 + 64 * images + 16 * (22 * (k / 2) + 20 + k % 2));
        low[row.offset + 15] ^= std::byte{1};
        reject([&] { (void)inspect_legacy_tex_array_pair(low, high, version); });
        low[row.offset + 15] ^= std::byte{1};
    }

    // Equal encoded sizes cannot substitute for matching pixel dimensions.
    low[8] = std::byte{3};
    reject([&] { (void)inspect_legacy_tex_array_pair(low, high, version); });
    low[8] = std::byte{4};
    low[28] &= std::byte{0xfe};
    reject([&] { (void)inspect_legacy_tex_array_pair(low, high, version); });
    low[28] |= std::byte{1};
    reject([&] { (void)inspect_legacy_tex_array_pair(low, high, 34); });
    reject([&] { (void)read_legacy_texture(low, version, high); });

    // A successful inspection must not grant TEX.10 array editing or
    // remove pre-existing TEX.190820018 document support.
    if (version == 10)
        reject([&] { (void)read_tex(low, version); });
    else
    {
        auto doc = read_tex(low, version);
        check(write_tex(doc) == low);
        doc.version = 10;
        doc.flags = 1;
        reject([&] { (void)write_tex(doc); });
    }
}
} // namespace

int main()
{
    for (auto version : {10u, 190820018u})
        for (auto images : {32u, 64u})
            test_pair(version, images);
    std::cout << "Legacy array pairing and operation boundaries passed\n";
}
