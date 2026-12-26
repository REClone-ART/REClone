#include "reclone/render/re2_static_model.hpp"

#include <bit>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;
using U32 = std::uint32_t;
constexpr U32 base = 162;

void check(bool valid)
{
    if (!valid) throw std::logic_error("MDF2.21 native edit regression");
}

void put(File& bytes, U32 at, U32 value)
{
    for (unsigned i = 0; i != 4; ++i)
        bytes.at(at + i) = static_cast<std::byte>((value >> (i * 8)) & 255);
}

File fixture()
{
    // One textureless material, a property starting at relative byte 4
    // and opaque padding on each side. The first value is at 2 mod 4.
    File data(base + 24);
    put(data, 0, 0x0046444d);
    put(data, 4, 0x00010001);
    put(data, 16, 120);
    put(data, 28, 24);
    put(data, 32, 1);
    put(data, 56, 96);
    put(data, 64, 96);
    put(data, 72, 120);
    put(data, 80, base);
    put(data, 88, 130);
    put(data, 96, 152);
    put(data, 112, 4);
    put(data, 116, 4);
    U32 cursor = 120;
    for (std::string_view name : {"Coat", "Lib/M.mmtr", "Tint"})
    {
        for (char c : name) { data.at(cursor) = static_cast<std::byte>(c); cursor += 2; }
        cursor += 2;
    }
    check(cursor == base);
    put(data, base, 0xffffffffu);
    put(data, base + 20, 0xffffffffu);
    return data;
}

template<class F> void reject(F attempt)
{
    try { (void)attempt(); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Unexpected MDF2.21 acceptance");
}
} // namespace

int main()
{
    const auto original = fixture();
    const auto patch = [](std::span<const std::byte> file, U32 version, U32 component, float value) {
        return write_re3_rt_mdf2_parameter(file, version, "Coat", "Tint", component, value);
    };
    for (U32 component = 0; component != 4; ++component)
    {
        const auto bits = component ? 0xc1234567u + component : 0x80000000u;
        auto expected = original;
        put(expected, base + 4 + 4 * component, bits);
        const auto edited = patch(original, 21, component, std::bit_cast<float>(bits));
        check(edited == expected);
        const auto rows = read_re3_rt_materials(edited);
        check(std::bit_cast<U32>(rows.at(0).parameters.at("Tint").at(component)) == bits);
        check(patch(edited, 21, component, 0.0f) == original);
    }
    for (U32 suffix : {0u, 10u, 13u, 23u}) reject([&] { return patch(original, suffix, 2, 1); });
    reject([&] { return write_re3_mdf2_parameter(original, 21, "Coat", "Tint", 2, 1); });
    reject([&] { return patch(original, 21, 4, 1); });
    reject([&] { return patch(original, 21, 0, std::numeric_limits<float>::quiet_NaN()); });
    for (std::size_t end = 0; end < original.size(); ++end)
        reject([&] { return patch(std::span(original).first(end), 21, 2, 1); });

    // The string reader must stop at the value pool boundary even though
    // there are more bytes in the file. Neither case has a complete label.
    for (auto at : {80u, base - 2})
    {
        auto truncated = original;
        if (at == 80) put(truncated, at, base - 2);
        else truncated.at(at) = std::byte{0x20};
        reject([&] { return patch(truncated, 21, 2, 1); });
    }

    // Flip each bit of the source. A valid mutation must keep the original
    // target position in this fixture, including when padding bits change.
    for (std::size_t i = 0; i < original.size() * 8; ++i)
    {
        auto source = original;
        source.at(i / 8) ^= static_cast<std::byte>(1u << (i % 8));
        auto expected = source;
        put(expected, base + 12, 0x3f800000);
        File edited;
        try { edited = patch(source, 21, 2, 1); }
        catch (const std::runtime_error&) { continue; }
        catch (const std::invalid_argument&) { continue; }
        check(edited == expected);
        const auto before = read_re3_rt_materials(source);
        check(patch(edited, 21, 2, before.at(0).parameters.at("Tint").at(2)) == source);
    }
    check(original == fixture());
}
