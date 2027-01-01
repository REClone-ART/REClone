#include "reclone/render/tex_document.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using Profile = Re3TexProfile;
using Channels = std::array<std::uint32_t, 4>;

void check(bool ok)
{
    if (!ok) throw std::logic_error("Unexpected RE3 TEX comparison");
}

template<class F> void reject(F operation)
{
    try { operation(); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Invalid comparison succeeded");
}

auto chain(Profile profile, unsigned gap, unsigned format, unsigned type)
{
    TexDocument doc{static_cast<std::uint32_t>(profile), format, (type << 7) | (gap ? 0u : 1u),
                    static_cast<std::uint16_t>(5u << gap), static_cast<std::uint16_t>(3u << gap),
                    1, 1, static_cast<std::uint8_t>(gap + 2), false, {}};
    for (unsigned i = 0; i < doc.mips; ++i)
    {
        const auto w = std::max(1u, unsigned(doc.width) >> i);
        const auto h = std::max(1u, unsigned(doc.height) >> i);
        const auto count = ((w + 3) / 4) * ((h + 3) / 4);
        auto& bytes = doc.levels.emplace_back(count * (format == 71 ? 8 : 16));
        if (format != 71)
            for (std::size_t j = 0; j < bytes.size(); j += 16) bytes[j] = std::byte{0x40};
    }
    return write_tex(doc);
}

void check_bc1(Profile profile, unsigned gap)
{
    auto low = chain(profile, 0, 71, 0);
    auto high = chain(profile, gap, 71, 0);
    // Two 5x3 blocks, then one 2x1 block. Use red and blue RGB565 endpoints.
    high.at(high.size() - 23) = std::byte{0xf8};
    low.at(low.size() - 8) = std::byte{0x1f};
    const auto a = low, b = high;
    auto result = compare_re3_tex_pair(low, high, profile);
    check(a == low && b == high);
    check(result.format == 71 && result.version == static_cast<unsigned>(profile));
    check(result.resident.flags == 1 && result.companion.flags == 0);
    check(result.resident.levels.size() == 2 && result.companion.levels.size() == gap + 2);
    check(result.leading_mips == gap && result.levels.size() == 2);
    check(result.resident.levels[0].offset == low.size() - 24);
    check(result.companion.levels[gap].offset == high.size() - 24);
    check(result.levels[0].changed_pixels == 12 && result.levels[1].changed_pixels == 2);
    const auto& t = result.totals;
    check(t.blocks == 3 && t.changed_blocks == 2 && t.pixels == 17 && t.changed_pixels == 14);
    check(t.changed_channels == Channels{12,0,2,0} && t.max_delta == Channels{255,0,255,0});
    check(result.type_name == (profile == Profile::Legacy ? "Base" : "Default"));
    reject([&] { (void)inspect_tex_pair_layout(low, high, result.version); });
    if (profile == Profile::Rt)
        reject([&] { verify_tex34_pair(read_tex(low, 34), read_tex(high, 34)); });
}

void check_bc7(Profile profile)
{
    const unsigned type = profile == Profile::Rt ? 12 : 11;
    auto a = chain(profile, 0, 98, type);
    auto b = chain(profile, 3, 98, type);
    const auto compare = [&] { return compare_re3_tex_pair(a, b, profile); };
    const auto x = compare();
    check(x.stored_type == type && x.type_value == 12 && x.type_name == "NormalRoughness");
    check(x.totals.changed_blocks == 0 && x.totals.changed_pixels == 0);
    b.back() ^= std::byte{0x80};
    const auto y = compare();
    check(y.totals.changed_blocks == 1 && y.totals.changed_pixels == 0);
    reject([&] { (void)inspect_tex_pair_layout(a, b, x.version); });
    for (const auto& row : x.companion.levels)
    {
        auto& prefix = b.at(row.offset + row.size - 16);
        prefix = std::byte{0};
        reject(compare);
        prefix = std::byte{0x40};
    }
    a.at(a.size() - 16) = std::byte{0};
    reject(compare);
    a.at(a.size() - 16) = std::byte{0x40};
    reject([&] { (void)compare_re3_tex_pair(a, b, static_cast<Profile>(10)); });
    reject([&] { (void)compare_re3_tex_pair(a, b, profile == Profile::Rt ? Profile::Legacy : Profile::Rt); });
    for (unsigned i : {0u, 4u, 16u, 20u, 24u, 28u})
    {
        a[i] ^= std::byte{1};
        reject(compare);
        a[i] ^= std::byte{1};
    }
    // A caller can pass a subspan with no native alignment.
    a.insert(a.begin(), std::byte{0});
    b.insert(b.begin(), std::byte{0});
    check(compare_re3_tex_pair(std::span(a).subspan(1), std::span(b).subspan(1),
                               profile).totals.changed_blocks == 1);
}

void check_profile(Profile profile)
{
    const bool legacy = profile == Profile::Legacy;
    for (unsigned i = 0; i < 32; ++i)
    {
        auto x = compare_re3_tex_pair(chain(profile, 0, 99, i), chain(profile, 1, 99, i), profile);
        check(x.stored_type == i);
        if (i < (legacy ? 18u : 20u))
            check(x.type_value == i + (legacy ? 1u : 0u) && !x.type_name.empty());
        else check(!x.type_value && x.type_name.empty());
        if (!legacy && i == 19) check(x.type_name == "BlackWhite");
    }
}
} // namespace

int main()
{
    for (const auto profile : {Profile::Legacy, Profile::Rt})
    {
        for (unsigned gap : {1u, 2u, 3u}) check_bc1(profile, gap);
        check_bc7(profile);
        check_profile(profile);
    }
    std::cout << "RE3 texture comparisons passed\n";
}
