#include "reclone/render/re2_texture.hpp"
#include "reclone/render/tex_document.hpp"

#include <array>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;

void check(bool ok)
{
    if (!ok) throw std::logic_error("Unexpected single-image TEX pair result");
}

template<class F>
void reject(F operation)
{
    try { operation(); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Accepted an invalid single-image pair");
}

void test(unsigned version, unsigned format, unsigned type)
{
    // One 512x512 chain ending at 8x8, and a 64x64 copy of its last four levels.
    constexpr std::array<unsigned, 7> blocks{16384, 4096, 1024, 256, 64, 16, 4};
    const unsigned unit = format == 71 ? 8 : 16;
    TexDocument high{version, format, type, 512, 512, 1, 1, 7, false, {}};
    for (unsigned i = 0; i < blocks.size(); ++i)
        high.levels.emplace_back(blocks[i] * unit, static_cast<std::byte>(0x40 + i));
    TexDocument low{version, format, type | 1, 64, 64, 1, 1, 4, false, {}};
    low.levels.assign(high.levels.begin() + 3, high.levels.end());
    auto a = write_tex(low);
    auto b = write_tex(high);
    const auto inspect = [&] { return inspect_tex_pair_layout(a, b, version); };
    const auto pair = inspect();
    check(pair.version == version && pair.format == format && pair.images == 1);
    check(pair.flags == low.flags && pair.companion_flags == high.flags);
    check(pair.mips == 4 && pair.companion_mips == 7 && pair.levels.size() == 4);
    check(pair.width == 64 && pair.height == 64 && pair.companion_width == 512 && pair.companion_height == 512);
    const unsigned header = version == 34 ? 40 : 32;
    unsigned offset = header + 16 * 4;
    unsigned other = header + 16 * 7 + 21504 * unit;
    for (unsigned m = 0; m < 4; ++m)
    {
        const auto& row = pair.levels.at(m);
        check(row.image == 0 && row.mip == m && row.companion_mip == m + 3);
        check(row.width == (64u >> m) && row.height == row.width);
        check(row.pitch == (16u >> m) * unit && row.size == blocks[m + 3] * unit);
        check(row.offset == offset && row.companion_offset == other);
        offset += blocks[m + 3] * unit;
        other += blocks[m + 3] * unit;
        for (auto* end : {&a.at(offset - 1), &b.at(other - 1)})
        {
            *end ^= std::byte{1};
            reject(inspect);
            *end ^= std::byte{1};
        }
    }
    check(offset == a.size() && other == b.size());
    // Each directory field is checked, even before the shared chain starts.
    for (unsigned m = 0; m < 7; ++m)
        for (unsigned field : {0u, 4u, 8u, 12u})
        {
            auto& byte = b.at(header + m * 16 + field);
            byte ^= std::byte{1};
            reject(inspect);
            byte ^= std::byte{1};
        }
    // A valid but different leading block has no resident counterpart.
    b.at(header + 16 * 7 + 1) ^= std::byte{1};
    check(inspect().levels.size() == 4);
    b.at(header + 16 * 7 + 1) ^= std::byte{1};
    check(a == write_tex(low) && b == write_tex(high));
    reject([&] { (void)inspect_tex_array_pair(a, b, version); });
    reject([&] { (void)inspect_legacy_tex_array_pair(a, b, version); });
    reject([&] { (void)inspect_tex_pair_layout(b, a, version); });
    reject([&] { (void)inspect_tex_pair_layout(a, b, 10); });
    if (version == 34)
        reject([&] { verify_tex34_pair(low, high); });
    else
        reject([&] { (void)read_legacy_texture(a, version, b); });
}
} // namespace

int main()
{
    test(190820018, 71, 0x400);
    test(190820018, 98, 0x580);
    test(190820018, 99, 0x500);
    test(34, 71, 0x480);
    test(34, 98, 0x600); // Generated equality control. The original RT BC7 pair differs.
    test(34, 99, 0x580);
    std::cout << "Single-image TEX pairs passed\n";
}
