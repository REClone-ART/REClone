#include "reclone/render/re2_static_model.hpp"
#include "reclone/render/mdf2.hpp"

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

void check_inspection(File bytes)
{
    using reclone::resource::Mdf2Profile;
    // Same physical record, explicitly chosen dependency versions.
    struct Example { Mdf2Profile profile; U32 suffix; std::string_view master; };
    constexpr Example examples[] = {
        {Mdf2Profile::Re8, 19, "natives/stm/lib/m.mmtr.2102188797"},
        {Mdf2Profile::Re2Rt, 21, "natives/stm/lib/m.mmtr.2109101635"},
        {Mdf2Profile::Re3Rt, 21, "natives/stm/lib/m.mmtr.2109101635"},
        {Mdf2Profile::Re7Rt, 21, "natives/stm/lib/m.mmtr.220128762"},
        {Mdf2Profile::MhRiseSunbreak, 23, "natives/stm/lib/m.mmtr.220427553"},
    };
    put(bytes, 104, 0x80000001u);
    put(bytes, 108, 0xffffffffu);
    put(bytes, base + 4, 0x80000000u);
    for (const auto& test : examples)
    {
        const auto doc = inspect_mdf2(bytes, test.suffix, test.profile);
        check(doc.size == bytes.size() && doc.suffix == test.suffix && doc.revision == 1);
        check(doc.rows.size() == 1 && doc.materials.size() == 1);
        const auto& row = doc.rows.at(0);
        check(row.offset == 16 && row.name_offset == 120 && row.master_offset == 130);
        check(row.master_path == "Lib/M.mmtr" && doc.materials.at(0).master == test.master);
        check(row.textures.empty() && row.properties.size() == 1 && row.gpbf_offset == 120);
        check(row.gpbf_counts[0] == 0 && row.gpbf_counts[1] == 0 && row.gpbf.empty());
        const auto& p = row.properties.at(0);
        check(p.name == "Tint" && p.name_offset == 152 && p.offset == 96);
        check(p.hashes[0] == 0x80000001u && p.hashes[1] == 0xffffffffu);
        check(row.value_offset + p.relative_offset == base + 4 && row.value_size == 24);
        check(std::bit_cast<U32>(doc.materials.at(0).parameters.at(p.name).at(0)) == 0x80000000u);
        for (const auto& other : examples)
            if (other.suffix != test.suffix)
            {
                reject([&] { return inspect_mdf2(bytes, other.suffix, test.profile); });
                reject([&] { return read_mdf2_materials(bytes, other.suffix, test.profile); });
            }
    }
    reject([&] { return inspect_mdf2(bytes, 21, static_cast<Mdf2Profile>(999)); });
}

void check_gpbf()
{
    using reclone::resource::Mdf2Profile;
    // Insert one pair after the property and share both labels with other
    // descriptors. The value block remains at 2 mod 4.
    auto data = fixture();
    data.insert(data.begin() + 120, 32, std::byte{});
    put(data, 16, 152);
    put(data, 40, 1);
    put(data, 44, 1);
    put(data, 80, base + 32);
    put(data, 88, 162);
    put(data, 96, 184);
    put(data, 120, 184);
    put(data, 128, 0x87654321u);
    put(data, 132, 0xfedcba98u);
    put(data, 136, 162);
    put(data, 144, 0x80000000u);
    put(data, 148, 0xffffffffu);
    const auto original = data;
    for (const auto& route : reclone::resource::mdf2_routes)
    {
        if (route.profile == Mdf2Profile::Sf6Viewer)
        {
            reject([&] { return inspect_mdf2(data, route.suffix, route.profile); });
            continue;
        }
        const auto doc = inspect_mdf2(data, route.suffix, route.profile);
        const auto& row = doc.rows.at(0);
        check(row.gpbf_offset == 120 && row.gpbf_counts[0] == 1 && row.gpbf_counts[1] == 1);
        check(row.gpbf.size() == 1 && row.value_offset == base + 32);
        const auto& pair = row.gpbf.front();
        check(pair.offset == 120 && pair.name_offset == 184 && pair.path_offset == 162);
        check(pair.name == "Tint" && pair.path == "Lib/M.mmtr");
        check(pair.hashes[0] == 0x87654321u && pair.hashes[1] == 0xfedcba98u);
        check(pair.words[0] == 0x80000000u && pair.words[1] == 0xffffffffu);
        reject([&] { return read_mdf2_materials(data, route.suffix, route.profile); });
    }
    reject([&] { return read_re3_rt_materials(data); });
    reject([&] { return read_re2_rt_materials(data); });
    for (float value : {0.0f, 1.0f})
        reject([&] { return write_re3_rt_mdf2_parameter(data, 21, "Coat", "Tint", 2, value); });
    check(data == original);

    const auto inspect = [](std::span<const std::byte> file) {
        return inspect_mdf2(file, 21, Mdf2Profile::Re3Rt);
    };
    for (std::size_t end = 0; end < data.size(); ++end)
        reject([&] { return inspect(std::span(data).first(end)); });

    // Try every possible byte offset in this fixture. Only the three
    // complete labels can be shared, including across name and path roles.
    for (auto field : {120u, 136u})
    {
        auto copy = original;
        for (U32 offset = 0; offset <= data.size(); ++offset)
        {
            put(copy, field, offset);
            if (offset == 152 || offset == 162 || offset == 184) (void)inspect(copy);
            else reject([&] { return inspect(copy); });
        }
        put(copy, field, 152);
        put(copy, field + 4, 1);
        reject([&] { return inspect(copy); });
    }
}
} // namespace

int main()
{
    const auto original = fixture();
    check_inspection(original);
    check_gpbf();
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
