
#include "reclone/core/binary_reader.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using reclone::core::BinaryReader;
using reclone::core::ByteOrder;

namespace
{

int failures = 0;

void check(bool condition, const std::string& message)
{
    if (!condition)
    {
        std::cerr << "[FAIL] " << message << '\n';
        ++failures;
    }
    else
    {
        std::cout << "[PASS] " << message << '\n';
    }
}

void test_little_endian()
{
    const std::vector<std::byte> data{
        std::byte{0x34}, std::byte{0x12}
    };

    BinaryReader reader(data);

    check(reader.read_u16() == 0x1234,
          "Read 16-bit little-endian integer");
    check(reader.eof(), "Reader reaches end of data");
}

void test_big_endian()
{
    const std::vector<std::byte> data{
        std::byte{0x12}, std::byte{0x34}
    };

    BinaryReader reader(data, ByteOrder::BigEndian);

    check(reader.read_u16() == 0x1234,
          "Read 16-bit big-endian integer");
}

void test_position()
{
    const std::vector<std::byte> data{
        std::byte{0x10}, std::byte{0x20}, std::byte{0x30}
    };

    BinaryReader reader(data);

    check(reader.position() == 0, "Initial position is zero");
    reader.skip(2);
    check(reader.position() == 2, "Skip updates position");
    check(reader.remaining() == 1, "Remaining byte count is correct");

    reader.seek(0);
    check(reader.position() == 0, "Seek resets position");
}

void test_out_of_range()
{
    const std::vector<std::byte> data{
        std::byte{0x01}
    };

    BinaryReader reader(data);

    bool threw = false;

    try
    {
        (void)reader.read_u32();
    }
    catch (const std::out_of_range&)
    {
        threw = true;
    }

    check(threw, "Reading beyond available data throws out_of_range");
}

} // namespace

int main()
{
    std::cout << "REClone BinaryReader Tests\n\n";

    test_little_endian();
    test_big_endian();
    test_position();
    test_out_of_range();

    std::cout << "\n";

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}
