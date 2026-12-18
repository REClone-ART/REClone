#include "reclone/core/binary_writer.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <stdexcept>

namespace reclone::core
{
void BinaryWriter::require(std::size_t count) const
{
    if (count > remaining())
    {
        throw std::out_of_range("BinaryWriter exceeds the output span.");
    }
}

void BinaryWriter::seek(std::size_t position)
{
    if (position > size())
    {
        throw std::out_of_range("BinaryWriter position outside the output span.");
    }
    position_ = position;
}

void BinaryWriter::skip(std::size_t count)
{
    require(count);
    position_ += count;
}

std::size_t BinaryWriter::padding(std::size_t alignment) const
{
    if (!alignment)
    {
        throw std::invalid_argument("BinaryWriter alignment must be positive.");
    }
    const auto remainder = position_ % alignment;
    return remainder ? alignment - remainder : 0;
}

void BinaryWriter::align(std::size_t alignment)
{
    skip(padding(alignment));
}

void BinaryWriter::align(std::size_t alignment, std::byte fill)
{
    const auto count = padding(alignment);
    require(count);
    std::ranges::fill(data_.subspan(position_, count), fill);
    position_ += count;
}

void BinaryWriter::write_bytes(std::span<const std::byte> bytes)
{
    require(bytes.size());
    if (!bytes.empty())
    {
        std::memmove(data_.data() + position_, bytes.data(), bytes.size());
        position_ += bytes.size();
    }
}

void BinaryWriter::write_string(std::string_view text)
{
    write_bytes(std::as_bytes(std::span(text)));
}

void BinaryWriter::write_utf16(std::u16string_view text)
{
    if (text.size() > remaining() / 2)
    {
        throw std::out_of_range("UTF-16 text exceeds the output span.");
    }
    // Move first so an overlapping view cannot corrupt unread units.
    const auto start = position_;
    write_bytes(std::as_bytes(std::span(text)));
    if ((order_ == ByteOrder::LittleEndian) != (std::endian::native == std::endian::little))
    {
        for (auto i = start; i < position_; i += 2)
        {
            std::swap(data_[i], data_[i + 1]);
        }
    }
}

void BinaryWriter::integer(std::uint64_t value, std::size_t width)
{
    require(width);
    for (std::size_t i = 0; i < width; ++i)
    {
        const auto shift = order_ == ByteOrder::LittleEndian ? i : width - 1 - i;
        data_[position_++] = static_cast<std::byte>((value >> (8 * shift)) & 0xff);
    }
}

void BinaryWriter::write_u8(std::uint8_t v) { integer(v, 1); }
void BinaryWriter::write_u16(std::uint16_t v) { integer(v, 2); }
void BinaryWriter::write_u32(std::uint32_t v) { integer(v, 4); }
void BinaryWriter::write_u64(std::uint64_t v) { integer(v, 8); }
void BinaryWriter::write_i8(std::int8_t v) { write_u8(static_cast<std::uint8_t>(v)); }
void BinaryWriter::write_i16(std::int16_t v) { write_u16(static_cast<std::uint16_t>(v)); }
void BinaryWriter::write_i32(std::int32_t v) { write_u32(static_cast<std::uint32_t>(v)); }
void BinaryWriter::write_i64(std::int64_t v) { write_u64(static_cast<std::uint64_t>(v)); }
void BinaryWriter::write_f32(float v) { write_u32(std::bit_cast<std::uint32_t>(v)); }
void BinaryWriter::write_f64(double v) { write_u64(std::bit_cast<std::uint64_t>(v)); }
} // namespace reclone::core
