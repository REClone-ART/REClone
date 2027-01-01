#include "reclone/render/re2_texture.hpp"
#include "reclone/render/tex_document.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;

void check(bool ok)
{
    if (!ok) throw std::logic_error("Unexpected nine-image array result");
}

template<class F>
void reject(F operation)
{
    try { operation(); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Accepted an invalid BC4 array");
}

// A 64x64 resident and a 512x512 companion. Both chains end at 8x8.
// Derive offsets from the known byte lengths independently of the reader.
constexpr std::array<unsigned, 7> sizes{131072, 32768, 8192, 2048, 512, 128, 32};
constexpr unsigned entry_count = 9;
constexpr unsigned resident_stride = 2720;
constexpr unsigned companion_stride = 174752;

File make_file(unsigned version, unsigned type, bool high)
{
    const unsigned start = high ? 0 : 3;
    const unsigned count = 7 - start;
    const bool rt = version == 34;
    unsigned offset = (rt ? 40 : 32) + 16 * entry_count * count;
    File bytes, body;
    auto word = [&](std::uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<std::byte>((value >> shift) & 255));
    };
    word(0x00584554);
    word(version);
    word(high ? 0x02000200 : 0x00400040);
    word(1u | (rt ? (entry_count << 16) | (count << 28) : (count << 16) | (entry_count << 24)));
    word(80);
    word(0xffffffff);
    word(0);
    word(type | (high ? 0u : 1u));
    if (rt) { word(0); word(0); }
    for (unsigned i = 0; i < entry_count; ++i)
        for (unsigned j = start; j < sizes.size(); ++j)
        {
            word(offset);
            word(0);
            word(1024u >> j);
            word(sizes[j]);
            body.insert(body.end(), sizes[j], static_cast<std::byte>(7 * i + j));
            offset += sizes[j];
        }
    bytes.insert(bytes.end(), body.begin(), body.end());
    return bytes;
}

void test(unsigned version, unsigned type)
{
    const unsigned header = version == 34 ? 40 : 32;
    auto a = make_file(version, type, false);
    auto b = make_file(version, type, true);
    auto inspect = [&] { return inspect_tex_array_pair(a, b, version); };
    const auto pair = inspect();
    check(pair.version == version && pair.format == 80 && pair.images == 9 && pair.levels.size() == 36);
    check(pair.flags == (type | 1) && pair.companion_flags == type);
    check(pair.mips == 4 && pair.companion_mips == 7 && pair.width == 64 && pair.companion_width == 512);
    for (unsigned i = 0; i < entry_count; ++i)
    {
        unsigned relative = 0;
        for (unsigned m = 0; m < 4; ++m)
        {
            const auto& row = pair.levels.at(4 * i + m);
            check(row.image == i && row.mip == m && row.companion_mip == m + 3);
            check(row.pitch == (128u >> m) && row.size == sizes[m + 3]);
            check(row.offset == header + 16 * 36 + i * resident_stride + relative);
            check(row.companion_offset == header + 16 * 63 + i * companion_stride + 172032 + relative);
            a.at(row.offset + row.size - 1) ^= std::byte{1};
            reject(inspect);
            a.at(row.offset + row.size - 1) ^= std::byte{1};
            relative += sizes[m + 3];
        }
        check(relative == resident_stride);
        for (unsigned m = 0; m < 3; ++m)
        {
            // Damage a different descriptor field on each leading level.
            auto& field = b.at(header + 16 * (7 * i + m) + std::array{4u, 8u, 12u}[m]);
            field ^= std::byte{1};
            reject(inspect);
            field ^= std::byte{1};
        }
    }
    check(inspect().levels.size() == 36);
    reject([&] { (void)inspect_tex_array_pair(a, b, 11); });
    if (version == 34)
    {
        reject([&] { (void)inspect_legacy_tex_array_pair(a, b, version); });
        reject([&] { verify_tex34_pair(read_tex(a, version), read_tex(b, version)); });
    }
    else
    {
        check(inspect_legacy_tex_array_pair(a, b, version).levels.size() == 36);
        reject([&] { (void)read_legacy_texture(a, version, b); });
    }
    if (version == 10)
        reject([&] { (void)read_tex(a, version); });
    else
        check(write_tex(read_tex(a, version)) == a && write_tex(read_tex(b, version)) == b);
}
} // namespace

int main()
{
    test(10, 0);
    test(190820018, 0x180);
    test(34, 0x200);
    std::cout << "Nine-image BC4 array pairs passed\n";
}
