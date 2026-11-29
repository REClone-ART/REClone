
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

    // Unsigned integer reading
    [[nodiscard]] std::uint8_t read_u8();
    [[nodiscard]] std::uint16_t read_u16();
    [[nodiscard]] std::uint32_t read_u32();
    [[nodiscard]] std::uint64_t read_u64();

    // Floating-point reading
    [[nodiscard]] float read_f32();
    [[nodiscard]] double read_f64();

    // Byte and string reading
    [[nodiscard]] std::span<const std::byte> read_bytes(
        std::size_t count
    );

    [[nodiscard]] std::string read_string(
        std::size_t length
    );

    [[nodiscard]] std::string read_c_string(
        std::size_t max_length
    );

private:
    std::span<const std::byte> data_;
    std::size_t position_ = 0;
    ByteOrder byte_order_;

    void ensure_available(std::size_t count) const;
};

} // namespace reclone::core
