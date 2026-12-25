#include "reclone/render/tex_document.hpp"

#include <algorithm>
#include <initializer_list>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;
using Bytes = std::span<const std::byte>;
constexpr std::uint32_t shared = 251111100;

void check(bool valid, const char* message)
{
    if (!valid) throw std::logic_error(message);
}

template<class Operation>
void reject(Operation operation)
{
    try { operation(); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Accepted an invalid TEX operation");
}

// Independently pack a padded 1x2 R8 mip and a tight 1x1 mip. Both virtual
// offsets exclude the optional stored directory. Padding is deliberately
// nonzero so a writer that regenerates it loses data.
File fixture(TexStorage storage)
{
    File file;
    const auto words = [&](std::initializer_list<std::uint32_t> values) {
        for (auto value : values)
            for (unsigned shift = 0; shift < 32; shift += 8)
                file.push_back(static_cast<std::byte>((value >> shift) & 255));
    };
    words({0x00584554, shared, 0x00020001, 0x20010001, 61, 0xffffffff, 0, 0, 0, 0});
    words({72, 0, 256, 512, 584, 0, 1, 1});
    if (storage == TexStorage::Stored) words({512, 0, 1, 512});
    for (auto pixel : {std::byte{17}, std::byte{34}})
    {
        file.push_back(pixel);
        file.insert(file.end(), 255, std::byte{0xfb});
    }
    file.push_back(std::byte{51});
    return file;
}

void test_rows(TexStorage storage)
{
    const bool stored = storage == TexStorage::Stored;
    const auto original = fixture(storage);
    auto source = original;
    const auto doc = read_tex(source, shared, storage);
    std::ranges::fill(source, std::byte{});
    check(write_tex(doc) == original, "Lost ownership of input or padding");
    check(doc.storage == storage && doc.row_padding.size() == 2 &&
          doc.row_padding[0].size() == 510 && doc.row_padding[1].empty(),
          "Wrong ownership of per-level padding");
    check(doc.levels.size() == 2 && doc.levels[0] == File{std::byte{17}, std::byte{34}} &&
          doc.levels[1] == File{std::byte{51}}, "Exposed padding as pixel data");
    check(decode_tex_slice(doc).rgba8 == std::vector<std::uint8_t>{17,0,0,255,34,0,0,255} &&
          decode_tex_slice(doc, 0, 1).rgba8 == std::vector<std::uint8_t>{51,0,0,255},
          "Wrong decoded R8 rows");

    auto edited = doc;
    replace_tex_level(edited, 0, edited.levels[0]);
    check(write_tex(edited) == original, "Aliased replacement lost input");
    reject([&] { replace_tex_level(edited, 2, doc.levels[1]); });
    reject([&] { replace_tex_level(edited, 0, doc.levels[1]); });
    if (stored) reject([&] { replace_tex_level(edited, 0, File{std::byte{4}, std::byte{34}}); });
    check(write_tex(edited) == original, "Rejected replacement mutated the input");
    replace_tex_level(edited, 0, File{std::byte{17}, std::byte{93}});
    auto expected = original;
    const auto start = stored ? 88u : 72u;
    expected[start + 256] = std::byte{93};
    check(write_tex(edited) == expected && write_tex(doc) == original, "Edit escaped target row");
    // On disk, the second byte of this chunk belongs to the first row's padding.
    edited.levels[0][0] = expected[start] = std::byte{4};
    if (stored)
    {
        reject([&] { (void)write_tex(edited); });
        reject([&] { (void)read_tex(expected, shared, storage); });
    }
    else check(write_tex(edited) == expected, "Classified an inline pixel as a stored chunk");

    edited = doc;
    edited.row_padding[0].pop_back();
    reject([&] { (void)write_tex(edited); });
    edited = doc;
    edited.row_padding.pop_back();
    reject([&] { (void)write_tex(edited); });
    edited = doc;
    edited.storage = TexStorage::Automatic;
    reject([&] { (void)write_tex(edited); });
    reject([&] { (void)read_tex(original, shared); });
    reject([&] { (void)read_tex(original, shared, stored ? TexStorage::Inline : TexStorage::Stored); });
    for (std::size_t n = 0; n < original.size(); ++n)
        reject([&] { (void)read_tex(Bytes(original).first(n), shared, storage); });

    // Some individual bit changes are valid. Every accepted change must
    // survive serialization exactly, including changes in opaque padding.
    auto changed = original;
    for (std::size_t i = 0; i < original.size(); ++i)
    {
        for (unsigned bit = 1; bit < 256; bit <<= 1)
        {
            changed[i] = original[i] ^ static_cast<std::byte>(bit);
            TexDocument parsed{};
            try { parsed = read_tex(changed, shared, storage); }
            catch (const std::runtime_error&) { continue; }
            catch (const std::invalid_argument&) { continue; }
            check(write_tex(parsed) == changed, "Mutation was silently normalized");
        }
        changed[i] = original[i];
    }
}

void test_creation()
{
    // Each encoded BC7 row has two blocks. Zero-filled padding is not a block.
    File blocks(64);
    for (unsigned i = 0; i < blocks.size(); i += 16) blocks[i] = std::byte{0x40};
    constexpr auto version = 143221013u;
    const auto doc = create_tex_level(version, 5, 7, 98, blocks);
    const auto encoded = write_tex(doc);
    check(encoded.size() == 56 + 512 && encoded[56 + 256] == std::byte{0x40},
          "Incorrect padded BC7 footprint");
    check(read_tex(encoded, version).levels.at(0) == blocks &&
          decode_tex_slice(doc).rgba8.size() == 5 * 7 * 4, "Lost partial BC7 edge blocks");
    reject([&] { (void)create_tex_level(version, 65541, 7, 98, blocks); });
    reject([&] { (void)create_tex_level(shared, 5, 7, 98, blocks); });
    reject([&] { (void)create_tex_level(version, 5, 7, 98, blocks, TexStorage::Stored); });
    reject([&] { (void)create_tex_level(241106027, 5, 7, 98, blocks, TexStorage::Inline); });
    reject([&] { (void)read_tex(encoded, version, static_cast<TexStorage>(99)); });
    auto bad = doc;
    bad.flags = 1;
    reject([&] { (void)write_tex(bad); });
    bad = doc;
    bad.levels[0][32] = std::byte{};
    reject([&] { (void)write_tex(bad); });
    bad = doc;
    bad.levels[0].pop_back();
    reject([&] { (void)write_tex(bad); });
    reject([&] { (void)decode_tex_slice(bad); });

    // A marker in the tight input may straddle rows. The padded chunk
    // starts with 04 00, so the two pixels remain valid.
    const File pixels{std::byte{4}, std::byte{0xfb}};
    const auto narrow = create_tex_level(241106027, 1, 2, 61, pixels);
    check(read_tex(write_tex(narrow), 241106027).levels.at(0) == pixels, "Misread R8 marker");
}
} // namespace

int main()
{
    test_rows(TexStorage::Inline);
    test_rows(TexStorage::Stored);
    test_creation();
    std::cout << "TEX profile, ownership and mutation checks passed\n";
}
