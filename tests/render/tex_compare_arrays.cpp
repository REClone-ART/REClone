#include "reclone/render/tex_document.hpp"

#include <array>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;
using Channels = std::array<std::uint32_t, 4>;

void check(bool ok)
{
    if (!ok) throw std::logic_error("Unexpected RE3 RT array comparison");
}

template<class F> void reject(F operation)
{
    try { operation(); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Invalid array comparison succeeded");
}

// Mode 6 with identical red endpoints and zero p-bits. Each image has
// different content so using the resident stride for both inputs is visible.
void set_red(File& file, std::size_t offset, unsigned red)
{
    const auto bits = 0x40u | (((red / 2) * 129u) << 7);
    for (unsigned i = 0; i < 3; ++i)
        file.at(offset + i) = static_cast<std::byte>((bits >> (8 * i)) & 255u);
}

File chain(unsigned images, bool high)
{
    TexDocument doc{};
    doc.version = 34;
    doc.format = 98;
    doc.flags = high ? 0x600 : 0x601;
    doc.width = high ? 23 : 5;
    doc.height = high ? 15 : 3;
    doc.depth = 1;
    doc.images = static_cast<std::uint8_t>(images);
    doc.mips = high ? 4 : 2;
    constexpr unsigned blocks[]{24, 6, 2, 1};
    for (unsigned image = 0; image < images; ++image)
        for (unsigned j = high ? 0 : 2; j < 4; ++j)
        {
            auto& data = doc.levels.emplace_back(16 * blocks[j]);
            for (std::size_t k = 0; k < data.size(); k += 16) set_red(data, k, 2 * image);
        }
    return write_tex(doc);
}

void exercise(unsigned n)
{
    auto a = chain(n, false);
    auto b = chain(n, true);
    const auto compare = [&] { return compare_re3_rt_tex_array_pair(a, b); };
    const auto equal = compare();
    check(equal.images.size() == n && equal.totals.blocks == n * 3 && equal.totals.pixels == n * 17);
    check(!equal.totals.changed_blocks && !equal.totals.changed_pixels);
    const auto first_a = 40 + n * 2 * 16;
    const auto first_b = 40 + n * 4 * 16;
    for (unsigned i = 0; i < n; ++i)
    {
        const auto& image = equal.images[i];
        check(image.version == 34 && image.format == 98 && image.leading_mips == 2);
        check(image.type_value == 12 && image.stored_type == 12 && image.type_name == "NormalRoughness");
        check(image.resident.flags == 0x601 && image.companion.flags == 0x600);
        check(image.resident.levels.size() == 2 && image.companion.levels.size() == 4);
        check(image.resident.levels[0].offset == first_a + 48 * i);
        check(image.companion.levels[0].offset == first_b + 528 * i);
        check(image.companion.levels[2].offset == first_b + 528 * i + 480);
        check(image.levels.size() == 2 && image.levels[0].pixels == 15 && image.levels[1].pixels == 2);
    }
    // Existing document verifier still accepts equality. The strict layout and
    // single-image diagnostics keep their previous, narrower scopes.
    verify_tex34_pair(read_tex(a, 34), read_tex(b, 34));
    reject([&] { (void)inspect_tex_pair_layout(a, b, 34); });
    reject([&] { (void)compare_re3_tex_pair(a, b, Re3TexProfile::Rt); });

    set_red(b, first_b, 222); // Leading level only.
    check(!compare().totals.changed_blocks);
    b[first_b + 527] ^= std::byte{1}; // Different indices, identical decoded values.
    set_red(a, first_a + 48 * (n / 2), 0); // Twelve logical pixels in the first block.
    set_red(b, b.size() - 32, 254); // Three logical pixels in a clipped edge block.
    const auto before_a = a, before_b = b;
    const auto changed = compare();
    check(a == before_a && b == before_b);
    check(changed.totals.changed_blocks == 3 && changed.totals.changed_pixels == 15);
    check(changed.totals.changed_channels == Channels{15, 0, 0, 0});
    check(changed.totals.max_delta == Channels{254 - 2 * (n - 1), 0, 0, 0});
    check(changed.images.front().levels[1].changed_blocks == 1 && !changed.images.front().totals.changed_pixels);
    check(changed.images[n / 2].levels[0].changed_pixels == 12);
    check(changed.images.back().levels[0].changed_pixels == 3);
    reject([&] { verify_tex34_pair(read_tex(a, 34), read_tex(b, 34)); });

    // A bad block in any mip of the final image must reject the entire report.
    const auto corrupt = [&](File& file, const auto& rows) {
        for (const auto& row : rows)
        {
            auto& prefix = file.at(row.offset + row.size - 16);
            const auto saved = prefix;
            prefix = std::byte{};
            reject(compare);
            prefix = saved;
        }
    };
    corrupt(a, equal.images.back().resident.levels);
    corrupt(b, equal.images.back().companion.levels);
    reject([&] { (void)compare_re3_rt_tex_array_pair(b, a); });
    reject([&] { (void)compare_re3_rt_tex_array_pair(a, chain(n == 32 ? 64 : 32, true)); });
    b.pop_back();
    reject(compare);
}
} // namespace

int main()
{
    for (unsigned n : {32u, 64u}) exercise(n);
    for (unsigned n : {1u, 9u, 31u, 33u, 63u, 65u})
        reject([&] { (void)compare_re3_rt_tex_array_pair(chain(n, false), chain(n, true)); });
    std::cout << "RE3 RT BC7 array comparisons passed\n";
}
