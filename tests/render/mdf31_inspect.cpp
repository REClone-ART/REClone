#include "reclone/render/mdf2.hpp"
#include "reclone/resource/format_versions.hpp"

#include <bit>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using namespace reclone::render;
using reclone::resource::Mdf2Profile;
using File = std::vector<std::byte>;
using U32 = std::uint32_t;
constexpr auto profile = Mdf2Profile::Sf6Viewer;

void check(bool valid)
{
    if (!valid) throw std::logic_error("SF6 Viewer MDF2.31 regression");
}

template<class F> void reject(F attempt)
{
    try { (void)attempt(); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Unexpected SF6 Viewer MDF2.31 acceptance");
}

void put(File& bytes, U32 at, U32 value)
{
    for (unsigned i = 0; i < 4; ++i)
        bytes.at(at + i) = static_cast<std::byte>((value >> (i * 8)) & 255);
}

File fixture(U32 pairs)
{
    // One 100-byte row ends at 116. The texture begins at 128 and
    // the property ends at 184. Eight zero bytes precede the GPBF table.
    const auto pool = 192 + 32 * pairs;
    const auto values = pool + 64;
    File data(values + 16);
    put(data, 0, 0x0046444d);
    put(data, 4, 0x00010001);
    put(data, 16, pool);
    put(data, 24, 0xff012345);
    put(data, 28, 12);
    put(data, 32, 1);
    put(data, 36, 1);
    put(data, 40, pairs);
    put(data, 44, pairs);
    put(data, 52, 5); // +32 bake is zero, +36 shader is five.
    put(data, 56, 0x80000001);
    put(data, 60, 0xfedcba98);
    put(data, 68, 160);
    put(data, 76, 128);
    put(data, 84, 192);
    put(data, 92, values);
    put(data, 100, pool + 8);
    put(data, 128, pool + 22);
    put(data, 144, pool + 30);
    put(data, 160, pool + 42);
    put(data, 176, 4);
    put(data, 180, 2);
    // Exact aliases across descriptor types. Names and paths are
    // determined by position even when the words look like other roles.
    for (U32 i = 0; i < pairs; ++i)
    {
        const auto offset = 192 + 32 * i;
        put(data, offset, pool + (i % 2 ? 42 : 22));
        put(data, offset + 8, i);
        put(data, offset + 12, 0xffffffffu - i);
        put(data, offset + 16, pool + (i % 2 ? 8 : 30));
        put(data, offset + 24, 0x80000000u + i);
        put(data, offset + 28, i);
    }
    U32 cursor = pool;
    for (std::string_view name : {"Mat", "A.mmtr", "Map", "T.tex", "Gain"})
    {
        for (char c : name) { data.at(cursor) = static_cast<std::byte>(c); cursor += 2; }
        cursor += 2;
    }
    check(cursor == pool + 52);
    put(data, values, 0xffffffff); // Opaque padding inside the value block.
    put(data, values + 4, 0x80000000);
    put(data, values + 8, 0x3f800000);
    return data;
}

Mdf2Inspection inspect(std::span<const std::byte> file)
{
    return inspect_mdf2(file, 31, profile);
}
} // namespace

int main()
{
    using reclone::resource::format_version;
    check(!format_version("sf6", "tex") && !format_version("sf6", "mmtr"));
    const auto data = fixture(2);
    const auto file = inspect(data);
    check(file.revision == 1 && file.suffix == 31 && file.size == 336);
    const auto& row = file.rows.at(0);
    const auto& material = file.materials.at(0);
    check(row.sf6 && row.sf6->bake_count == 0 && row.sf6->flags_b == 0xfedcba98);
    check(row.sf6->shader_lods == 0 && row.sf6->lod_redirect == 0);
    check(material.name_hash == 0xff012345 && material.shader_type == 5 && material.flags == 0x80000001);
    check(row.texture_table == 128 && row.property_table == 160 && row.gpbf_offset == 192);
    check(row.name_offset == 256 && row.value_offset == 320 && row.value_size == 12);
    check(row.gpbf.size() == 2 && row.gpbf[0].name == "Map" && row.gpbf[0].path == "T.tex");
    check(row.gpbf[1].offset == 224 && row.gpbf[1].name == "Gain" && row.gpbf[1].path == "A.mmtr");
    check(row.gpbf[1].hashes[1] == 0xfffffffe && row.gpbf[1].words[0] == 0x80000001);
    check(std::bit_cast<U32>(material.parameters.at("Gain").at(0)) == 0x80000000);
    check(material.parameters.at("Gain").at(1) == 1.0f);
    check(material.master == "natives/stm/a.mmtr" && material.textures.at("Map") == "natives/stm/t.tex");
    check(file.key_candidates.at(material.master).size() == 2);
    check(file.key_candidates.at(material.textures.at("Map")).size() == 2);
    for (const auto& route : reclone::resource::mdf2_routes)
        if (route.profile != profile)
        {
            reject([&] { return inspect_mdf2(data, 31, route.profile); });
            if (route.suffix != 31)
                reject([&] { return inspect_mdf2(data, route.suffix, profile); });
            else
                check(inspect_mdf2(data, route.suffix, profile).profile == profile);
        }
    for (U32 pairs : {0u, 1u, 2u, 8190u})
    {
        const auto bytes = fixture(pairs);
        check(inspect(bytes).rows.at(0).gpbf.size() == pairs);
        reject([&] { return read_mdf2_materials(bytes, 31, profile); });
    }
    reject([] { return inspect(fixture(8191)); }); // 8193 descriptors in all.
    for (std::size_t end = 0; end < data.size(); ++end)
        reject([&] { return inspect(std::span(data).first(end)); });

    // Count, bake, LOD, table and value pointers, including upper halves.
    for (U32 offset : {40u, 44u, 48u, 64u, 68u, 72u, 76u, 80u, 84u, 88u, 92u, 96u, 108u, 112u})
        for (unsigned bit = 0; bit < 32; ++bit)
        {
            auto modified = data;
            modified.at(offset + bit / 8) ^= static_cast<std::byte>(1u << (bit % 8));
            reject([&] { return inspect(modified); });
        }
    for (U32 offset : {192u, 208u, 224u, 240u})
        for (U32 pointer = 0; pointer <= data.size(); ++pointer)
        {
            auto modified = data;
            put(modified, offset, pointer);
            if (pointer == 256 || pointer == 264 || pointer == 278 || pointer == 286 || pointer == 298)
                (void)inspect(modified);
            else
                reject([&] { return inspect(modified); });
        }
}
