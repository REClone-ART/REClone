
#include "reclone/core/binary_reader.hpp"

#include <bit>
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

template <typename Function>
void check_throws(Function function, const std::string& message)
{
    bool threw = false;

    try
    {
        function();
    }
    catch (const std::out_of_range&)
    {
        threw = true;
    }

    check(threw, message);
}

void test_integer_reading()
{
    const std::vector<std::byte> data{
        std::byte{0x34}, std::byte{0x12},
        std::byte{0x78}, std::byte{0x56},
        std::byte{0x34}, std::byte{0x12},
        std::byte{0xEF}, std::byte{0xCD},
        std::byte{0xAB}, std::byte{0x90}
    };

    BinaryReader reader(data);

    check(reader.read_u8() == 0x34, "Read u8");
    check(reader.read_u16() == 0x5678, "Read u16");
    check(reader.read_u32() == 0xCDEF1234, "Read u32");
    check(reader.read_u32() == 0x000090AB, "Read remaining u32");
}

void test_big_endian()
{
    const std::vector<std::byte> data{
        std::byte{0x12}, std::byte{0x34},
        std::byte{0x56}, std::byte{0x78}
    };

    BinaryReader reader(data, ByteOrder::BigEndian);

    check(reader.read_u16() == 0x1234, "Read big-endian u16");
    check(reader.read_u16() == 0x5678, "Read second big-endian u16");
}

void test_position()
{
    const std::vector<std::byte> data{
        std::byte{0x10}, std::byte{0x20}, std::byte{0x30}
    };

    BinaryReader reader(data);

    check(reader.position() == 0, "Initial position is zero");
    check(reader.size() == 3, "Reader reports correct size");

    reader.skip(2);

    check(reader.position() == 2, "Skip updates position");
    check(reader.remaining() == 1, "Remaining byte count is correct");

    reader.seek(0);

    check(reader.position() == 0, "Seek resets position");
}

void test_floating_point()
{
    const std::uint32_t float_bits = 0x3F800000;
    const std::uint64_t double_bits = 0x3FF0000000000000ULL;

    std::vector<std::byte> data;

    for (int i = 0; i < 4; ++i)
        data.push_back(static_cast<std::byte>((float_bits >> (i * 8)) & 0xFF));

    for (int i = 0; i < 8; ++i)
        data.push_back(static_cast<std::byte>((double_bits >> (i * 8)) & 0xFF));

    BinaryReader reader(data);

    check(reader.read_f32() == 1.0f, "Read 32-bit floating-point value");
    check(reader.read_f64() == 1.0, "Read 64-bit floating-point value");
}

void test_read_bytes_and_strings()
{
    const std::vector<std::byte> data{
        std::byte{'R'}, std::byte{'E'},
        std::byte{'C'}, std::byte{'L'},
        std::byte{'O'}, std::byte{'N'},
        std::byte{'E'}, std::byte{0}
    };

    BinaryReader reader(data);

    const auto bytes = reader.read_bytes(3);

    check(bytes.size() == 3, "Read byte range");
    check(reader.read_string(4) == "LONE", "Read fixed-length string");
    check(reader.read_c_string(1).empty(), "Read empty C string at terminator");
}

void test_out_of_range()
{
    const std::vector<std::byte> data{
        std::byte{0x01}
    };

    BinaryReader reader(data);

    check_throws(
        [&reader] { (void)reader.read_u32(); },
        "Reading beyond available data throws out_of_range"
    );

    check_throws(
        [&reader] { reader.seek(2); },
        "Seeking beyond data throws out_of_range"
    );

    check_throws(
        [&reader] { reader.skip(2); },
        "Skipping beyond data throws out_of_range"
    );
}

} // namespace

int main()
{
    std::cout << "REClone BinaryReader Tests\n\n";

    test_integer_reading();
    test_big_endian();
    test_position();
    test_floating_point();
    test_read_bytes_and_strings();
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
