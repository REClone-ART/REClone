#include "reclone/core/binary_writer.hpp"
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
constexpr auto profile = Mdf2Profile::Sf6Reasy;

void check(bool valid)
{
    if (!valid) throw std::logic_error("Packed REasy MDF2.31 regression");
}

template<class F> void reject(F attempt)
{
    try { (void)attempt(); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Unexpected packed REasy MDF2.31 acceptance");
}

File fixture(U32 levels)
{
    // One row, texture, property and GPBF pair. The three descriptor
    // tables start at 4 mod 8. Each level has one nonempty list.
    File bytes(266 + 28 * levels);
    reclone::core::BinaryWriter w(bytes);
    w.write_u32(0x0046444d);
    w.write_u16(1);
    w.write_u16(1);
    w.write_u64(0);
    w.write_u64(204);
    for (U32 word : {1u, 12u, 1u, 1u, 1u, 1u, 9u, 5u, 7u, 0x80000000u, levels})
        w.write_u32(word);
    for (U32 pointer : {148u, 116u, 172u, 254u, 208u, levels ? 266u : 0u})
        w.write_u64(pointer);
    check(w.position() == 116);
    w.write_u64(224);
    w.write_u64(0x1234);
    w.write_u64(228);
    w.write_i32(-17);
    w.write_u32(0);
    w.write_u64(240);
    w.write_u64(0x5678);
    w.write_u32(4);
    w.write_u16(1);
    w.write_u16(0xffff);
    w.write_u64(224); // GPBF and texture both point at the first T.
    w.write_u64(0x1234);
    w.write_u64(248);
    w.write_u32(0);
    w.write_u32(1);
    check(w.position() == 204);
    for (std::u16string_view text : {u"M", u"A.mmtrs", u"T", u"T.tex", u"X", u"T", u"GG"})
    {
        w.write_utf16(text);
        w.write_u16(0);
    }
    check(w.position() == 254);
    w.write_u32(0);
    w.write_f32(-0.0f);
    w.write_u32(0);
    for (U32 i = 0; i < levels; ++i)
    {
        const auto start = 266 + 16 * levels + 12 * i;
        w.write_u64(start);
        w.write_u64(start + (i % 2 ? 4 : 8));
    }
    for (U32 i = 0; i < levels; ++i)
    {
        w.write_u32(1 - i % 2);
        w.write_u32(i % 2);
        w.write_u32(0);
    }
    check(w.eof());
    return bytes;
}

Mdf2Inspection inspect(std::span<const std::byte> bytes)
{
    return inspect_mdf2(bytes, 31, profile);
}
} // namespace

int main()
{
    const auto data = fixture(2);
    const auto doc = inspect(data);
    check(doc.profile == profile && doc.size == 322);
    const auto& row = doc.rows.at(0);
    check(row.sf6 && row.sf6->bake_count == 9 && row.sf6->flags_b == 0x80000000);
    check(row.texture_table == 116 && row.property_table == 148 && row.gpbf_offset == 172);
    check(row.textures.at(0).locked == -17 && row.properties.at(0).component_locked == 0xffff);
    check(row.gpbf.at(0).name_offset == row.textures.at(0).name_offset && row.gpbf.at(0).path == "GG");
    check(row.value_offset == 254 && row.sf6->shader_lods == 2 && row.sf6->lod_redirect == 266);
    const auto& lod = row.sf6->lod_redirects;
    check(lod.size() == 2 && lod[0].offset == 266 && lod[1].offset == 282);
    check(lod[0].texture_indices_offset == 298 && lod[0].gpbf_indices_offset == 306);
    check(lod[1].texture_indices_offset == 310 && lod[1].gpbf_indices_offset == 314);
    check(lod[0].texture_indices == std::vector<std::int32_t>{0} && lod[0].gpbf_indices.empty());
    check(lod[1].gpbf_indices == std::vector<std::int32_t>{0} && lod[1].texture_indices.empty());
    check(std::bit_cast<U32>(doc.materials.at(0).parameters.at("X").at(0)) == 0x80000000);
    check(doc.key_candidates.at("natives/stm/a.mmtrs").size() == 2);
    check(!reclone::resource::format_version("sf6", "mmtrs"));
    reject([&] { return read_mdf2_materials(data, 31, profile); });
    reject([&] { return inspect_mdf2(data, 31, Mdf2Profile::Sf6Viewer); });
    reject([&] { return inspect_mdf2(data, 21, profile); });
    check(inspect(fixture(0)).rows.at(0).sf6->lod_redirects.empty());
    check(inspect(fixture(8189)).rows.at(0).sf6->lod_redirects.size() == 8189);
    reject([] { return inspect(fixture(8190)); });

    for (std::size_t end = 0; end < data.size(); ++end)
        reject([&] { return inspect(std::span(data).first(end)); });
    // Flip every bit of both LOD fields and the entire tail, including
    // zero lengths, all absolute pointer halves and the two indices.
    for (std::size_t i = 0; i < data.size(); ++i)
    {
        if (i < 266 && !(i >= 64 && i < 68) && !(i >= 108 && i < 116)) continue;
        for (unsigned bit = 0; bit < 8; ++bit)
        {
            auto bad = data;
            bad[i] ^= static_cast<std::byte>(1u << bit);
            reject([&] { return inspect(bad); });
        }
    }
}
