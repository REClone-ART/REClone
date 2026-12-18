#include "reclone/core/binary_writer.hpp"

#include <array>
#include <bit>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace
{
using namespace reclone::core;

void check(bool condition)
{
    if (!condition)
    {
        throw std::runtime_error("BinaryWriter check failed.");
    }
}

void scalars(ByteOrder order)
{
    std::array<std::byte, 52> data{};
    BinaryWriter out(data, order);
    out.write_u8(0xaa);
    out.write_u16(0x1234);
    out.write_u32(0x89abcdefu);
    out.write_u64(0xfedcba9876543210ull);
    out.write_i8(-128);
    out.write_i16(-2);
    out.write_i32(-12345);
    out.write_i64((std::numeric_limits<std::int64_t>::min)());
    out.write_f32(std::bit_cast<float>(0x7fc01337u));
    out.write_f64(-0.0);
    out.write_string(std::string_view("a\0", 2));
    out.write_utf16(std::u16string_view(u"A\0\u1234Z", 4));
    check(out.eof() && out.position() == 52);
    check(data[1] == (order == ByteOrder::LittleEndian ? std::byte{0x34} : std::byte{0x12}));
    BinaryReader in(data, order);
    check(in.read_u8() == 0xaa && in.read_u16() == 0x1234);
    check(in.read_u32() == 0x89abcdefu && in.read_u64() == 0xfedcba9876543210ull);
    check(in.read_i8() == -128 && in.read_i16() == -2 && in.read_i32() == -12345);
    check(in.read_i64() == (std::numeric_limits<std::int64_t>::min)());
    check(in.read_u32() == 0x7fc01337u && in.read_u64() == (1ull << 63));
    check(in.read_string(2) == std::string("a\0", 2));
    check(in.read_utf16(4) == std::u16string(u"A\0\u1234Z", 4));
}

void bounds()
{
    std::array<std::byte, 8> bytes{};
    bytes.fill(std::byte{0xa5});
    BinaryWriter writer(bytes);
    writer.write_u8(7);
    writer.align(3);
    check(writer.position() == 3 && bytes[1] == std::byte{0xa5});
    writer.align(5, std::byte{0x22});
    writer.write_u8(9);
    check(bytes[3] == std::byte{0x22} && bytes[4] == std::byte{0x22});
    const auto before = bytes;
    const auto reject = [&](auto action) {
        try { action(); }
        catch (const std::out_of_range&)
        {
            check(bytes == before && writer.position() == 6);
            return;
        }
        throw std::runtime_error("Expected a bounds failure.");
    };
    const auto maximum = (std::numeric_limits<std::size_t>::max)();
    reject([&] { writer.seek(maximum); });
    reject([&] { writer.skip(maximum); });
    reject([&] { writer.align(maximum, std::byte{0}); });
    reject([&] { writer.write_u32(42); });
    reject([&] { writer.write_utf16(u"ab"); });
    reject([&] { writer.write_string("abc"); });
    try { writer.align(0); check(false); }
    catch (const std::invalid_argument&) {}
    writer.seek(1);
    writer.write_bytes(std::span(bytes).first(7));
    check(writer.eof() && bytes[1] == before[0] && bytes[6] == before[5]);
    writer.write_bytes({});
}
} // namespace

int main()
{
    try
    {
        scalars(ByteOrder::LittleEndian);
        scalars(ByteOrder::BigEndian);
        bounds();
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
