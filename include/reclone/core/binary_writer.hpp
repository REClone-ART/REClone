#pragma once

#include "reclone/core/binary_reader.hpp"

#include <string_view>

namespace reclone::core
{
// Fixed caller-owned storage. Each operation checks the entire requested
// extent before changing the cursor or the destination.
class BinaryWriter
{
public:
    explicit BinaryWriter(std::span<std::byte> data, ByteOrder order = ByteOrder::LittleEndian)
        : data_(data), order_(order) {}

    [[nodiscard]] std::size_t position() const noexcept { return position_; }
    [[nodiscard]] std::size_t size() const noexcept { return data_.size(); }
    [[nodiscard]] std::size_t remaining() const noexcept { return size() - position_; }
    [[nodiscard]] bool eof() const noexcept { return remaining() == 0; }

    void seek(std::size_t position);
    void skip(std::size_t count);
    // Preserve existing gaps unless an explicit fill byte is supplied.
    void align(std::size_t alignment);
    void align(std::size_t alignment, std::byte fill);
    void write_bytes(std::span<const std::byte> bytes);
    void write_string(std::string_view text);
    void write_utf16(std::u16string_view text);
    void write_u8(std::uint8_t value);
    void write_u16(std::uint16_t value);
    void write_u32(std::uint32_t value);
    void write_u64(std::uint64_t value);
    void write_i8(std::int8_t value);
    void write_i16(std::int16_t value);
    void write_i32(std::int32_t value);
    void write_i64(std::int64_t value);
    void write_f32(float value);
    void write_f64(double value);

private:
    std::span<std::byte> data_;
    ByteOrder order_;
    std::size_t position_ = 0;
    void require(std::size_t count) const;
    std::size_t padding(std::size_t alignment) const;
    void integer(std::uint64_t value, std::size_t width);
};
} // namespace reclone::core
