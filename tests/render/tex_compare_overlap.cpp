#include "reclone/render/tex_document.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;

void check(bool ok)
{
    if (!ok) throw std::logic_error("Unexpected RE3 RT BC7 mip overlap");
}

template<class F> void reject(F operation)
{
    try { operation(); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Accepted an invalid mip overlap");
}

// Solid BC7 mode 6 with identical red endpoints.
void red(File& bytes, std::size_t offset, unsigned value)
{
    const auto bits = 64u | (((value / 2) * 129u) << 7);
    for (unsigned i = 0; i < 3; ++i)
        bytes.at(offset + i) = static_cast<std::byte>((bits >> (8 * i)) & 255u);
}

File chain(bool resident, unsigned count = 4, unsigned images = 1, unsigned type = 12)
{
    TexDocument doc{};
    doc.version = 34;
    doc.format = 98;
    doc.flags = (type << 7) | (resident ? 1u : 0u);
    doc.width = resident ? 9 : 18;
    doc.height = resident ? 5 : 10;
    doc.depth = 1;
    doc.images = static_cast<std::uint8_t>(images);
    doc.mips = static_cast<std::uint8_t>(count);
    for (unsigned i = 0; i < images * count; ++i)
    {
        const auto mip = i % count;
        const auto w = std::max(1u, unsigned(doc.width) >> mip);
        const auto h = std::max(1u, unsigned(doc.height) >> mip);
        auto& payload = doc.levels.emplace_back(16 * ((w + 3) / 4) * ((h + 3) / 4));
        for (std::size_t pos = 0; pos < payload.size(); pos += 16)
            red(payload, pos, 2 * (mip + unsigned(resident)));
    }
    return write_tex(doc);
}

void exercise()
{
    auto a = chain(true);
    auto b = chain(false);
    const auto compare = [&] { return compare_re3_rt_tex_overlap(a, b); };
    const auto x = compare();
    check(x.version == 34 && x.format == 98 && x.stored_type == 12 && x.type_name == "NormalRoughness");
    check(x.leading_mips == 1 && x.levels.size() == 3);
    check(x.resident.levels.size() == 4 && x.companion.levels.size() == 4);
    check(x.resident.levels.back().width == 1 && x.resident.levels.back().offset == a.size() - 16);
    check(x.companion.levels.front().offset == 104 && x.companion.levels.front().size == 240);
    check(x.companion.levels[1].offset == 344 && x.resident.levels.front().offset == 104);
    check(x.totals.blocks == 8 && x.totals.pixels == 55 && x.totals.changed_blocks == 0);
    check(x.levels[0].pixels == 45 && x.levels[1].pixels == 8 && x.levels[2].pixels == 2);

    // Valid changes confined to either unmatched end have no effect on totals.
    red(a, a.size() - 16, 100);
    red(b, 104, 120);
    check(compare().totals.changed_blocks == 0);
    red(a, 104 + 5 * 16, 42); // One visible pixel in the lower right block.
    b[x.companion.levels[2].offset + 15] ^= std::byte{1}; // New selectors, same color.
    red(b, b.size() - 16, 76);
    const auto before_a = a, before_b = b;
    const auto y = compare();
    check(before_a == a && before_b == b);
    check(y.totals.changed_blocks == 3 && y.totals.changed_pixels == 3);
    check(y.levels[0].changed_pixels == 1 && y.levels[1].changed_pixels == 0 && y.levels[2].changed_pixels == 2);
    check(y.totals.changed_channels == std::array<std::uint32_t, 4>{3, 0, 0, 0});
    check(y.totals.max_delta == std::array<std::uint32_t, 4>{70, 0, 0, 0});

    // A real difference must never mask invalid blocks, even at unmatched ends.
    const auto corrupt = [&](File& file, const auto& levels) {
        for (const auto& row : levels)
        {
            auto& byte = file.at(row.offset + row.size - 16);
            const auto saved = byte;
            byte = std::byte{};
            reject(compare);
            byte = saved;
        }
    };
    corrupt(a, x.resident.levels);
    corrupt(b, x.companion.levels);
    check(before_a == a && before_b == b);
    reject([&] { (void)compare_re3_tex_pair(a, b, Re3TexProfile::Rt); });
    reject([&] { (void)compare_re3_rt_tex_array_pair(a, b); });
    reject([&] { (void)inspect_tex_pair_layout(a, b, 34); });
    reject([&] { verify_tex34_pair(read_tex(a, 34), read_tex(b, 34)); });
    reject([&] { (void)compare_re3_rt_tex_overlap(b, a); });
    reject([&] { (void)compare_re3_rt_tex_overlap(a, chain(false, 5)); });
    reject([&] { (void)compare_re3_rt_tex_overlap(chain(true, 1), chain(false, 1)); });
    reject([&] { (void)compare_re3_rt_tex_overlap(chain(true, 2, 32), chain(false, 2, 32)); });
    const auto z = compare_re3_rt_tex_overlap(chain(true, 2, 1, 20), chain(false, 2, 1, 20));
    check(z.stored_type == 20 && !z.type_value && z.type_name.empty() && z.levels.size() == 1);
}
} // namespace

int main()
{
    exercise();
    std::cout << "RE3 RT BC7 mip overlap passed\n";
}
