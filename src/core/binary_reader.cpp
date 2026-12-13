
#include "reclone/core/binary_reader.hpp"

#include <algorithm>
#include <bit>
#include <stdexcept>
#include <type_traits>

namespace reclone::core
{

namespace
{

template <typename T>
T read_integer(
    std::span<const std::byte> data,
    std::size_t position,
    ByteOrder byte_order
)
{
    static_assert(std::is_unsigned_v<T>);

    std::uint64_t value = 0;

    for (std::size_t i = 0; i < sizeof(T); ++i)
    {
        const auto byte = std::to_integer<std::uint8_t>(
            data[position + i]
        );

        if (byte_order == ByteOrder::LittleEndian)
        {
            value |= static_cast<std::uint64_t>(byte)
                << (i * 8);
        }
        else
        {
            value = (value << 8) | byte;
        }
    }

    return static_cast<T>(value);
}

} // namespace

BinaryReader::BinaryReader(
    std::span<const std::byte> data,
    ByteOrder byte_order
)
    : data_(data),
      byte_order_(byte_order)
{
}

std::size_t BinaryReader::position() const noexcept
{
    return position_;
}

std::size_t BinaryReader::size() const noexcept
{
    return data_.size();
}

std::size_t BinaryReader::remaining() const noexcept
{
    return data_.size() - position_;
}

bool BinaryReader::eof() const noexcept
{
    return position_ == data_.size();
}

void BinaryReader::ensure_available(
    std::size_t count
) const
{
    if (count > remaining())
    {
        throw std::out_of_range(
            "BinaryReader: attempted to read beyond available data"
        );
    }
}

void BinaryReader::seek(std::size_t position)
{
    if (position > data_.size())
    {
        throw std::out_of_range(
            "BinaryReader: seek position exceeds data size"
        );
    }

    position_ = position;
}

void BinaryReader::skip(std::size_t count)
{
    ensure_available(count);
    position_ += count;
}

void BinaryReader::align(std::size_t alignment)
{
    if (alignment == 0)
    {
        throw std::invalid_argument(
            "BinaryReader: alignment must be nonzero"
        );
    }

    const auto remainder = position_ % alignment;

    if (remainder != 0)
    {
        skip(alignment - remainder);
    }
}

std::uint8_t BinaryReader::read_u8()
{
    ensure_available(1);

    return std::to_integer<std::uint8_t>(
        data_[position_++]
    );
}

std::uint16_t BinaryReader::read_u16()
{
    ensure_available(sizeof(std::uint16_t));

    const auto value = read_integer<std::uint16_t>(
        data_, position_, byte_order_
    );

    position_ += sizeof(value);

    return value;
}

std::uint32_t BinaryReader::read_u32()
{
    ensure_available(sizeof(std::uint32_t));

    const auto value = read_integer<std::uint32_t>(
        data_, position_, byte_order_
    );

    position_ += sizeof(value);

    return value;
}

std::uint64_t BinaryReader::read_u64()
{
    ensure_available(sizeof(std::uint64_t));

    const auto value = read_integer<std::uint64_t>(
        data_, position_, byte_order_
    );

    position_ += sizeof(value);

    return value;
}

std::int8_t BinaryReader::read_i8()
{
    return std::bit_cast<std::int8_t>(read_u8());
}

std::int16_t BinaryReader::read_i16()
{
    return std::bit_cast<std::int16_t>(read_u16());
}

std::int32_t BinaryReader::read_i32()
{
    return std::bit_cast<std::int32_t>(read_u32());
}

std::int64_t BinaryReader::read_i64()
{
    return std::bit_cast<std::int64_t>(read_u64());
}

float BinaryReader::read_f32()
{
    return std::bit_cast<float>(read_u32());
}

double BinaryReader::read_f64()
{
    return std::bit_cast<double>(read_u64());
}

std::span<const std::byte> BinaryReader::read_bytes(
    std::size_t count
)
{
    ensure_available(count);

    const auto result = data_.subspan(
        position_, count
    );

    position_ += count;

    return result;
}

std::string BinaryReader::read_string(
    std::size_t length
)
{
    const auto bytes = read_bytes(length);

    if (bytes.empty())
    {
        return {};
    }

    return std::string(
        reinterpret_cast<const char*>(bytes.data()),
        bytes.size()
    );
}

std::string BinaryReader::read_c_string(
    std::size_t max_length
)
{
    std::string result;

    result.reserve(
        std::min(max_length, remaining())
    );

    while (result.size() < max_length && !eof())
    {
        const auto character = read_u8();

        if (character == 0)
        {
            break;
        }

        result.push_back(
            static_cast<char>(character)
        );
    }

    return result;
}

std::u16string BinaryReader::read_utf16(
    std::size_t code_units
)
{
    if (code_units > remaining() / 2)
    {
        throw std::out_of_range(
            "BinaryReader: truncated UTF-16 data"
        );
    }

    std::u16string result;
    result.reserve(code_units);

    for (std::size_t i = 0; i < code_units; ++i)
    {
        result.push_back(
            static_cast<char16_t>(read_u16())
        );
    }

    return result;
}

} // namespace reclone::core
