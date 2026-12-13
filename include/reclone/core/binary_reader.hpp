
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace reclone::core
{

enum class ByteOrder
{
    LittleEndian,
    BigEndian
};

class BinaryReader
{
public:
    // The input buffer must remain valid for the
    // entire lifetime of this reader.
    explicit BinaryReader(
        std::span<const std::byte> data,
        ByteOrder byte_order = ByteOrder::LittleEndian
    );

    // Stream position information
    [[nodiscard]] std::size_t position() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t remaining() const noexcept;
    [[nodiscard]] bool eof() const noexcept;

    // Position control
    void seek(std::size_t position);
    void skip(std::size_t count);

    // Align relative to the beginning of the input buffer.
    // Alignment must be greater than zero.
    void align(std::size_t alignment);

    // Unsigned integer reading
    [[nodiscard]] std::uint8_t read_u8();
    [[nodiscard]] std::uint16_t read_u16();
    [[nodiscard]] std::uint32_t read_u32();
    [[nodiscard]] std::uint64_t read_u64();

    // Signed integer reading
    [[nodiscard]] std::int8_t read_i8();
    [[nodiscard]] std::int16_t read_i16();
    [[nodiscard]] std::int32_t read_i32();
    [[nodiscard]] std::int64_t read_i64();

    // Floating-point reading
    [[nodiscard]] float read_f32();
    [[nodiscard]] double read_f64();

    // Byte range reading
    [[nodiscard]] std::span<const std::byte> read_bytes(
        std::size_t count
    );

    // Fixed-length string reading
    [[nodiscard]] std::string read_string(
        std::size_t length
    );

    // Read until a null terminator, EOF or maximum length.
    [[nodiscard]] std::string read_c_string(
        std::size_t max_length
    );

    // Read a fixed number of UTF-16 code units using
    // the configured byte order. Null code units are preserved.
    [[nodiscard]] std::u16string read_utf16(
        std::size_t code_units
    );

private:
    std::span<const std::byte> data_;
    std::size_t position_ = 0;
    ByteOrder byte_order_;

    void ensure_available(std::size_t count) const;
};

} // namespace reclone::core
