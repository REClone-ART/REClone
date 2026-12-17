
#include "reclone/core/binary_reader.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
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
        std::byte{0x34},
        std::byte{0x78}, std::byte{0x56},
        std::byte{0x34}, std::byte{0x12},
        std::byte{0xEF}, std::byte{0xCD},
        std::byte{0xAB}, std::byte{0x90},
        std::byte{0x00}, std::byte{0x00}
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
        std::byte{0x56}, std::byte{0x78},
        std::byte{0x9a}, std::byte{0xbc},
        std::byte{0xde}, std::byte{0xf0}
    };

    BinaryReader reader(data, ByteOrder::BigEndian);

    check(reader.read_u16() == 0x1234, "Read big-endian u16");
    check(reader.read_u16() == 0x5678, "Read second big-endian u16");
    check(reader.read_u32() == 0x9abcdef0u, "Read big-endian u32");
    reader.seek(0);
    check(reader.read_u64() == 0x123456789abcdef0ull, "Read big-endian u64");
}

void test_position()
{
    const std::vector<std::byte> data{
        std::byte{0x10},
        std::byte{0x20},
        std::byte{0x30}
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
    {
        data.push_back(
            static_cast<std::byte>(
                (float_bits >> (i * 8)) & 0xFF
            )
        );
    }

    for (int i = 0; i < 8; ++i)
    {
        data.push_back(
            static_cast<std::byte>(
                (double_bits >> (i * 8)) & 0xFF
            )
        );
    }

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

void test_signed_integers()
{
    const std::vector<std::byte> data{
        // -1 (8-bit)
        std::byte{0xFF},

        // -2 (16-bit)
        std::byte{0xFE}, std::byte{0xFF},

        // -3 (32-bit)
        std::byte{0xFD}, std::byte{0xFF},
        std::byte{0xFF}, std::byte{0xFF},

        // -4 (64-bit)
        std::byte{0xFC}, std::byte{0xFF},
        std::byte{0xFF}, std::byte{0xFF},
        std::byte{0xFF}, std::byte{0xFF},
        std::byte{0xFF}, std::byte{0xFF}
    };

    BinaryReader reader(data);

    check(reader.read_i8() == -1, "Read signed i8");
    check(reader.read_i16() == -2, "Read signed i16");
    check(reader.read_i32() == -3, "Read signed i32");
    check(reader.read_i64() == -4, "Read signed i64");
    check(reader.eof(), "Signed integer reader reached EOF");
}

void test_alignment()
{
    const std::vector<std::byte> data(16);

    BinaryReader reader(data);

    reader.skip(1);
    reader.align(4);

    check(reader.position() == 4, "Align to 4 bytes");

    reader.align(4);

    check(
        reader.position() == 4,
        "Already aligned position is unchanged"
    );

    reader.skip(1);
    reader.align(8);

    check(reader.position() == 8, "Align to 8 bytes");

    check_throws(
        [&reader] { reader.align(32); },
        "Reject alignment beyond buffer"
    );

    check(
        reader.position() == 8,
        "Failed alignment preserves position"
    );

    bool invalid_alignment = false;

    try
    {
        reader.align(0);
    }
    catch (const std::invalid_argument&)
    {
        invalid_alignment = true;
    }

    check(invalid_alignment, "Reject zero alignment");
}

void test_utf16()
{
    const std::vector<std::byte> data{
        std::byte{0x41}, std::byte{0x00},
        std::byte{0xA9}, std::byte{0x03}
    };

    BinaryReader reader(data);

    check(
        reader.read_utf16(2) == u"A\u03A9",
        "Read UTF-16LE string"
    );

    check(reader.eof(), "UTF-16 reader reached EOF");

    reader.seek(0);

    check_throws(
        [&reader] { (void)reader.read_utf16(3); },
        "Reject truncated UTF-16 string"
    );

    check(
        reader.position() == 0,
        "Failed UTF-16 read preserves position"
    );

    check_throws(
        [&reader]
        {
            (void)reader.read_utf16(
                std::numeric_limits<std::size_t>::max()
            );
        },
        "Reject excessive UTF-16 length"
    );

    const std::vector<std::byte> big_endian{
        std::byte{0x03}, std::byte{0xA9}
    };

    BinaryReader be_reader(
        big_endian,
        ByteOrder::BigEndian
    );

    check(
        be_reader.read_utf16(1) == u"\u03A9",
        "Read UTF-16BE string"
    );
}

void test_string_boundaries()
{
    const std::vector<std::byte> data{
        std::byte{'R'},
        std::byte{'E'},
        std::byte{0}
    };

    BinaryReader reader(data);

    check(
        reader.read_c_string(
            std::numeric_limits<std::size_t>::max()
        ) == "RE",
        "Bound C-string allocation by remaining data"
    );

    check(reader.eof(), "C-string reader reached EOF");

    const std::vector<std::byte> empty_data;
    BinaryReader empty_reader(empty_data);

    check(
        empty_reader.read_string(0).empty(),
        "Read empty fixed-length string"
    );

    check(
        empty_reader.read_c_string(0).empty(),
        "Read empty C string"
    );

    check(
        empty_reader.read_utf16(0).empty(),
        "Read empty UTF-16 string"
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
    test_signed_integers();
    test_alignment();
    test_utf16();
    test_string_boundaries();

    std::cout << "\n";

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";

    return 0;
}
