#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reclone::resource::dxil
{
struct Record
{
    std::uint32_t code;
    std::size_t bit_offset; // Abbreviation ID, measured from the start of DXBC.
    std::vector<std::uint64_t> operands;
};

struct Block
{
    std::uint32_t id;
    std::vector<Record> records;
    std::vector<Block> children;
};

struct Bitcode
{
    std::size_t bitcode_offset; // BC magic, in bytes from the start of DXBC.
    Block module;
    std::uint64_t feature_info{}; // No evidence without one well-sized SFI0 part.
};

// Read the program part of a PS 6.6 container. Reflection and other parts
// cannot supply executable records. This is a structural check only.
[[nodiscard]] Bitcode read_bitcode(std::span<const std::byte> payload);
} // namespace reclone::resource::dxil
