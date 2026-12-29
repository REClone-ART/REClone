#pragma once

#include "dxil_bitstream.hpp"
#include "dxil_module.hpp"

#include <stdexcept>
#include <string_view>

namespace reclone::resource::dxil
{
inline void check(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

using Words = std::span<const std::uint64_t>;
std::string ascii(Words words);

enum class Tag
{
    Void, I1, I8, I16, I32, I64, F32, Metadata, Pointer, Array, Vector, Struct, Function,
    Handle, Bind, Properties, RetI, RetF, Dimensions, SamplerState, SamplerComparisonState
};

struct Type
{
    Tag tag;
    // Functions begin with the return type. Structs contain the field types.
    std::vector<std::size_t> parts{};
    std::uint64_t count{};
};

std::vector<Type> read_types(const Block& block);
void read_constants(const Block& block, std::span<const Type> types, PixelShader& shader);
void read_metadata(const Block& module, std::span<const Type> types, std::size_t entry,
                   std::string_view name, PixelShader& shader);
} // namespace reclone::resource::dxil
