#include "resource/dxil_bitstream.hpp"
#include "reclone/core/binary_writer.hpp"

#include <stdexcept>

namespace
{
using File = std::vector<std::byte>;
using reclone::core::BinaryWriter;
using reclone::resource::dxil::read_bitcode;

void check(bool valid)
{
    if (!valid) throw std::logic_error("DXIL bitstream regression");
}

void reject(std::span<const std::byte> data)
{
    try { (void)read_bitcode(data); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Unexpected DXIL bitstream acceptance");
}

constexpr std::size_t bc = 84;

// A structural module, independent of the compiler-generated shader tests.
// STAT contains a decoy BC signature. The program and its offsets follow it.
struct Stream
{
    File bytes = File(bc + 4);
    std::size_t position = (bc + 4) * 8;

    void put(std::uint32_t value, unsigned count)
    {
        bytes.resize((position + count + 7) / 8);
        for (unsigned i = 0; i < count; ++i, ++position)
            if ((value >> i) & 1u) bytes[position / 8] |= std::byte{1} << (position % 8);
    }

    std::size_t begin(std::uint32_t id)
    {
        put(1, id == 8 ? 2 : 3);
        put(id, 8);
        put(3, 4);
        put(0, static_cast<unsigned>((32 - position % 32) % 32));
        put(0, 32);
        return bytes.size() - 4;
    }

    void end(std::size_t length)
    {
        put(0, 3);
        put(0, static_cast<unsigned>((32 - position % 32) % 32));
        BinaryWriter w(bytes);
        w.seek(length);
        w.write_u32(static_cast<std::uint32_t>((bytes.size() - length - 4) / 4));
    }

    File finish(std::size_t module)
    {
        end(module);
        auto size = static_cast<std::uint32_t>(bytes.size());
        BinaryWriter w(bytes);
        w.write_string("DXBC");
        w.seek(20);
        for (auto v : {1u, size, 2u, 40u, 52u}) w.write_u32(v);
        w.write_string("STAT");
        w.write_u32(4);
        w.write_u32(0xdec04342);
        w.write_string("DXIL");
        for (auto v : {size - 60, 0x66u, (size - 60) / 4}) w.write_u32(v);
        w.write_string("DXIL");
        for (auto v : {0x106u, 16u, size - 84, 0xdec04342u}) w.write_u32(v);
        return bytes;
    }
};

template<class Write> void invalid(Write write)
{
    Stream s;
    const auto module = s.begin(8);
    write(s);
    reject(s.finish(module));
}

// Put SFI0 after the executable. The inner bitcode also moves because
// the directory needs another offset.
File with_features(const File& original, std::uint64_t flags)
{
    auto data = original;
    data.insert(data.begin() + 40, 4, std::byte{});
    const auto at = static_cast<std::uint32_t>(data.size());
    data.resize(at + 16);
    BinaryWriter w(data);
    w.seek(24);
    for (auto v : {at + 16, 3u, 44u, 56u, at}) w.write_u32(v);
    w.seek(at);
    w.write_string("SFI0");
    w.write_u32(8);
    w.write_u64(flags);
    return data;
}
} // namespace

int main()
{
    Stream s;
    const auto module = s.begin(8);
    s.put(3, 3); s.put(1, 6); s.put(1, 6); // Unabbreviated, one 64-bit VBR operand
    for (unsigned i = 0; i < 12; ++i) s.put(63, 6);
    s.put(15, 6);

    const auto info = s.begin(0);
    s.put(3, 3); s.put(1, 6); s.put(1, 6); s.put(11, 6); // SETBID 11
    s.put(2, 3); s.put(4, 5);
    s.put(1, 1); s.put(7, 8); // Literal record code
    s.put(2, 4); s.put(16, 5); s.put(2, 5); // Fixed32 (VBR5 width)
    s.put(6, 4); s.put(8, 4); // Array of Char6
    s.end(info);

    const auto child = s.begin(11);
    s.put(2, 3); s.put(2, 5); // Local abbreviation after inherited ID 4
    s.put(2, 4); s.put(3, 5); // Fixed3 code
    s.put(4, 4); s.put(4, 5); // VBR4 scalar
    const auto bit = s.position;
    s.put(4, 3); s.put(0xfedcba98, 32); s.put(6, 6);
    for (auto c : {0u, 26u, 52u, 61u, 62u, 63u}) s.put(c, 6);
    s.put(5, 3); s.put(6, 3); s.put(11, 4); s.put(2, 4);
    s.end(child);

    const auto bytes = s.finish(module);
    const auto result = read_bitcode(bytes);
    check(result.bitcode_offset == bc && result.module.id == 8);
    check(result.feature_info == 0);
    constexpr std::uint64_t flags = 0x8000000006000000ull;
    auto features = with_features(bytes, flags);
    const auto tagged = read_bitcode(features);
    check(tagged.feature_info == flags && tagged.bitcode_offset == bc + 4);
    // A second part with the SFI0 label but only four bytes disqualifies both.
    BinaryWriter writer(features);
    writer.seek(44);
    writer.write_string("SFI0");
    check(read_bitcode(features).feature_info == 0);
    check(result.module.records.at(0).operands.at(0) == UINT64_MAX);
    const auto& records = result.module.children.at(1).records;
    check(records.size() == 2 && records[0].code == 7 && records[0].bit_offset == bit);
    check(records[0].operands == std::vector<std::uint64_t>{0xfedcba98, 'a', 'A', '0', '9', '.', '_'});
    check(records[1].code == 6 && records[1].operands == std::vector<std::uint64_t>{19});

    for (std::size_t i = 0; i < bytes.size(); ++i) reject(std::span(bytes).first(i));
    for (auto at : {0u, 20u, 24u, 28u, 32u, 36u, 44u, 52u, 56u, 60u, 64u, 68u, 72u, 76u, 80u,
                    84u, 88u, 92u})
    {
        auto bad = bytes;
        bad[at] ^= std::byte{1};
        reject(bad);
    }
    for (auto at : {info, child, module})
    {
        auto bad = bytes;
        bad[at] = std::byte{0xff};
        reject(bad);
    }
    auto duplicate = bytes;
    duplicate[40] = std::byte{'D'}; duplicate[41] = std::byte{'X'};
    duplicate[42] = std::byte{'I'}; duplicate[43] = std::byte{'L'};
    reject(duplicate);

    invalid([](Stream& b) { b.put(4, 3); }); // Unknown abbreviation
    invalid([](Stream& b) { b.put(2, 3); b.put(0, 5); }); // Empty definition
    invalid([](Stream& b) { b.put(2, 3); b.put(1, 5); b.put(4, 4); b.put(1, 5); }); // VBR1
    invalid([](Stream& b) { b.put(2, 3); b.put(1, 5); b.put(6, 4); }); // Array as code
    invalid([](Stream& b) { b.put(3, 3); for (int i = 0; i < 14; ++i) b.put(63, 6); });
    invalid([](Stream& b) { b.put(3, 3); b.put(1, 6); for (int i = 0; i < 4; ++i) b.put(63, 6); });
    invalid([](Stream& b) {
        const auto block = b.begin(0);
        b.put(2, 3); b.put(1, 5); b.put(1, 1); b.put(7, 8); // Missing SETBID
        b.end(block);
    });
}
