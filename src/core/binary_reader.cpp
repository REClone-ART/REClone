
#include "reclone/core/binary_reader.hpp"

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

    T value = 0;

    for (std::size_t i = 0; i < sizeof(T); ++i)
    {
        const auto byte = std::to_integer<std::uint8_t>(
            data[position + i]
        );

        if (byte_order == ByteOrder::LittleEndian)
        {
            value |= static_cast<T>(byte) << (i * 8);
        }
        else
        {
            value = static_cast<T>(
                (value << 8) | static_cast<T>(byte)
            );
        }
    }

    return value;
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
    return position_ >= data_.size();
}

void BinaryReader::ensure_available(std::size_t count) const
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

    position_ += sizeof(std::uint16_t);

    return value;
}

std::uint32_t BinaryReader::read_u32()
{
    ensure_available(sizeof(std::uint32_t));

    const auto value = read_integer<std::uint32_t>(
        data_, position_, byte_order_
    );

    position_ += sizeof(std::uint32_t);

    return value;
}

std::uint64_t BinaryReader::read_u64()
{
    ensure_available(sizeof(std::uint64_t));

    const auto value = read_integer<std::uint64_t>(
        data_, position_, byte_order_
    );

    position_ += sizeof(std::uint64_t);

    return value;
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

    const auto result = data_.subspan(position_, count);

    position_ += count;

    return result;
}

std::string BinaryReader::read_string(
    std::size_t length
)
{
    const auto bytes = read_bytes(length);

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
    result.reserve(max_length);

    while (result.size() < max_length && !eof())
    {
        const auto character = read_u8();

        if (character == 0)
        {
            break;
        }

        result.push_back(static_cast<char>(character));
    }

    return result;
}

} // namespace reclone::core
