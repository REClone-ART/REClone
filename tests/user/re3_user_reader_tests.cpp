#include "reclone/user/re3_user_reader.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using namespace reclone::user;
using Bytes = std::vector<std::uint8_t>;

void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

void put(Bytes& bytes, std::size_t at, std::uint64_t value, std::size_t width = 4)
{
    for (std::size_t i = 0; i < width; ++i)
    {
        bytes.at(at + i) = static_cast<std::uint8_t>(value >> (8 * i));
    }
}

// Constructed independently of the reader. A deliberately nonzero gap
// separates the two instance records from the opaque four-byte payload.
Bytes fixture(std::size_t base = 48, std::size_t table = 52)
{
    Bytes bytes(base + 84, 0);
    put(bytes, 0, 0x00525355);
    put(bytes, 16, 48, 8);
    put(bytes, 24, 48, 8);
    put(bytes, 32, base, 8);
    put(bytes, 40, 0x0123456789abcdefull, 8);
    put(bytes, base, 0x005a5352);
    put(bytes, base + 4, 16);
    put(bytes, base + 8, 1);
    put(bytes, base + 12, 2);
    put(bytes, base + 24, table, 8);
    put(bytes, base + 32, 80, 8);
    put(bytes, base + 40, 80, 8);
    put(bytes, base + 48, 1);
    put(bytes, base + table + 8, 0x12345678);
    put(bytes, base + table + 12, 0xabcdef01);
    put(bytes, base + 76, 0xa5a5a5a5);
    put(bytes, base + 80, 0xefbeadde);
    return bytes;
}

void reject(std::span<const std::uint8_t> bytes)
{
    const auto result = Re3UserReader{}.read(bytes);
    require(!result.succeeded() && !result.document && !result.error_message.empty(),
            "Invalid input returned a partial document or no explanation");
}

void test_positions()
{
    for (std::size_t base = 48; base < 64; base += 2)
    {
        for (auto table : {52u, 56u})
        {
            auto bytes = fixture(base, table);
            const auto original = bytes;
            const auto result = Re3UserReader{}.read(bytes);
            require(result.succeeded(), "Expected structural success");
            require(bytes == original, "Input changed");
            bytes.clear();
            const auto& d = *result.document;
            require(d.rsz_offset() == base && d.rsz_size() == 84, "Incorrect RSZ extent");
            require(d.reserved == 0x0123456789abcdefull, "Lost opaque header word");
            require(d.rsz.header.instance_info_offset == table &&
                    d.rsz.header.data_offset == 80, "Changed relative offsets");
            require(d.rsz.object_table.size() == 1 && d.rsz.object_table[0] == 1 &&
                    d.rsz.instances.size() == 2 && d.rsz.instances[1].type_id == 0x12345678 &&
                    d.rsz.instances[1].crc == 0xabcdef01, "Incorrect table values");
            require(d.rsz.data == Bytes({0xde, 0xad, 0xbe, 0xef}), "Incorrect opaque payload");
            auto reconstructed = d.prefix;
            reconstructed.insert(reconstructed.end(), d.rsz.raw_data.begin(), d.rsz.raw_data.end());
            require(reconstructed == original, "Original bytes lost");
        }
    }
}

void test_extents()
{
    auto bytes = fixture();
    for (std::size_t i = 0; i < 128; ++i)
    {
        reject(std::span<const std::uint8_t>(bytes).first(i));
    }
    bytes.resize(128);
    const auto empty = Re3UserReader{}.read(bytes);
    require(empty.succeeded() && empty.document->rsz.data.empty(), "Empty payload is structural");
    for (auto offset : {16, 24, 88})
    {
        put(bytes, offset, 0, 8);
    }
    require(Re3UserReader{}.read(bytes).succeeded(), "Absent optional tables");

    struct Change { std::size_t at; std::uint64_t value; std::size_t width = 4; };
    for (const auto& change : std::vector<Change>{
        {0, 0}, {4, 0xffffffff}, {8, 1}, {12, 1}, {16, 47, 8}, {24, 49, 8},
        {32, 40, 8}, {32, 49, 8}, {32, ~0ull, 8}, {48, 0}, {52, 8}, {52, 3},
        {56, 0xffffffff}, {60, 65537}, {64, 1}, {72, 51, 8}, {80, 67, 8},
        {88, ~0ull, 8}, {96, 2}, {96, 0}, {100, 1}, {104, 1}, {108, 0}
    })
    {
        auto wrong = fixture();
        put(wrong, change.at, change.value, change.width);
        reject(wrong);
    }

    auto decoy = fixture(112);
    put(decoy, 32, 48, 8);
    reject(decoy); // no magic scanning to recover the valid block at 112
}

void test_paths()
{
    auto bytes = fixture(82);
    put(bytes, 4, 1);
    put(bytes, 8, 1);
    put(bytes, 24, 56, 8);
    put(bytes, 48, 72, 8);
    put(bytes, 64, 76, 8);
    put(bytes, 72, 'X', 2);
    put(bytes, 76, 'Y', 2);
    require(Re3UserReader{}.read(bytes).succeeded(), "Two outer path records");

    for (auto at : {48, 64})
    {
        for (auto pointer : {71u, 81u, 82u})
        {
            auto bad = bytes;
            put(bad, at, pointer, 8);
            reject(bad);
        }
    }
    auto bad = bytes;
    put(bad, 52, 1);
    reject(bad); // tools disagree on nonzero upper word
    bad = bytes;
    put(bad, 24, 55, 8);
    reject(bad);
    bad = bytes;
    std::fill(bad.begin() + 76, bad.begin() + 82, 0x41);
    reject(bad);

    bytes = fixture();
    bytes.resize(48 + 104);
    put(bytes, 64, 1);
    put(bytes, 80, 104, 8);
    put(bytes, 128, 1);
    put(bytes, 136, 96, 8); // relative to RSZ, not the file
    put(bytes, 144, 'Z', 2);
    require(Re3UserReader{}.read(bytes).succeeded(), "RSZ-relative UserData path");
    for (auto pointer : {95u, 103u, 144u})
    {
        bad = bytes;
        put(bad, 136, pointer, 8);
        reject(bad);
    }
    put(bytes, 128, 2);
    reject(bytes);
}
} // namespace

int main()
{
    try
    {
        test_positions();
        test_extents();
        test_paths();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
