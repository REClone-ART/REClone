#include "reclone/core/binary_writer.hpp"
#include "reclone/render/mdf2.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using namespace reclone::render;
using reclone::resource::Mdf2Route;
using File = std::vector<std::byte>;
using U32 = std::uint32_t;
constexpr std::uint64_t opaque = 0xfedcba9876543210ULL;

void check(bool valid, const char* field)
{
    if (!valid) throw std::logic_error(field);
}

template<class F> void reject(F attempt, const char* field)
{
    try { (void)attempt(); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error(std::string("Unexpected acceptance of ") + field);
}

// Generated little-endian records, one texture and one two-component property.
// Each string has a physical copy even when its pointer aliases an earlier one.
File fixture(U32 stride, U32 pairs, U32 gap = 4)
{
    const bool re7 = stride == 72;
    const auto texture = 16 + stride;
    const auto property = texture + (re7 ? 24 : 32);
    const auto gpbf = property + 24;
    const auto pool = gpbf + 32 * pairs;
    const auto base = pool + 38 + 8 * pairs;
    File data(base + gap + 12);
    reclone::core::BinaryWriter w(data);
    w.write_u32(0x0046444d);
    w.write_u16(1);
    w.write_u16(1);
    w.write_u64(0);
    w.write_u64(pool);
    w.write_u32(0x87654321);
    if (re7) w.write_u64(opaque);
    w.write_u32(gap + 12);
    w.write_u32(1);
    if (stride == 104) w.write_u32(4); // One reserved float after the last component.
    w.write_u32(1);
    if (stride >= 80)
    {
        w.write_u32(pairs);
        w.write_u32(pairs);
    }
    if (stride >= 100) w.write_u32(11);
    w.write_u32(0x80000007);
    w.write_u32(0xf0000005);
    if (stride >= 100)
    {
        w.write_u32(0x80000091);
        if (stride == 108) w.write_u64(opaque);
        w.write_u32(0);
    }
    w.write_u64(property);
    w.write_u64(texture);
    if (stride >= 80) w.write_u64(gpbf);
    w.write_u64(base);
    w.write_u64(pool + 4);
    if (stride >= 100) w.write_u64(0);
    check(w.position() == texture, "generated row width");
    w.write_u64(pool + 18);
    w.write_u32(1);
    w.write_u32(2);
    w.write_u64(pool + 22);
    if (!re7)
    {
        w.write_i32(-17);
        w.write_u32(0);
    }
    w.write_u64(pool + 34);
    w.write_u32(3);
    w.write_u32(4);
    w.write_u32(re7 ? 2 : gap);
    w.write_u32(re7 ? gap : 0x80010002u);
    for (U32 i = 0; i < pairs; ++i)
    {
        w.write_u64(pool + 38 + 8 * i);
        w.write_u32(5);
        w.write_u32(6);
        w.write_u64(pool + 42);
        w.write_u32(0xdeadbeef);
        w.write_u32(1);
    }
    check(w.position() == pool, "generated descriptor extents");
    for (std::u16string_view text : {u"A", u"M.mmtr", u"T", u"T.tex", u"X"})
    {
        w.write_utf16(text);
        w.write_u16(0);
    }
    for (U32 i = 0; i < pairs; ++i)
    {
        w.write_u16(i ? 'W' : 'V');
        w.write_u16(0);
        w.write_u16('P');
        w.write_u16(0);
    }
    check(w.position() == base, "generated value offset");
    w.skip(gap);
    w.write_f32(-0.0f);
    w.write_f32(2.0f);
    w.write_u32(0);
    check(w.eof(), "generated end");
    return data;
}

void resistance_empty_name()
{
    using reclone::resource::Mdf2Profile;
    // One 64-byte row, no textures, one property and three UTF-16 strings.
    File data(128);
    reclone::core::BinaryWriter w(data);
    w.write_u32(0x0046444d);
    w.write_u16(1);
    w.write_u16(1);
    w.write_u64(0);
    w.write_u64(104);
    w.write_u32(0x81f16f39u);
    w.write_u32(4);
    w.write_u32(1);
    w.write_u32(0);
    w.write_u32(7);
    w.write_u32(9);
    w.write_u64(80);
    w.write_u64(80);
    w.write_u64(124);
    w.write_u64(106);
    w.write_u64(120);
    w.write_u32(3);
    w.write_u32(4);
    w.write_u32(0);
    w.write_u32(1);
    w.write_u16(0);
    w.write_utf16(u"M.mmtr");
    w.write_u16(0);
    w.write_utf16(u"X");
    w.write_u16(0);
    w.write_f32(3.5f);
    check(w.eof(), "textureless Resistance fixture size");

    const auto inspect = [](std::span<const std::byte> bytes) {
        return inspect_mdf2(bytes, 13, Mdf2Profile::Resistance);
    };
    const auto doc = inspect(data);
    const auto& row = doc.rows.at(0);
    const auto& material = doc.materials.at(0);
    check(material.name.empty() && material.name_hash == 0x81f16f39u && material.mdf_index == 0 &&
          row.name_offset == 104 && row.master_offset == 106 && row.master_path == "M.mmtr" &&
          row.textures.empty() && material.parameters.at("X").at(0) == 3.5f, "empty material name");
    for (std::size_t end = 0; end < data.size(); ++end)
        reject([&] { return inspect(std::span(data).first(end)); }, "truncated unnamed material");
    reject([&] { return read_mdf2_materials(data, 13, Mdf2Profile::Resistance); }, "semantic read");
    reject([&] { return inspect_mdf2(data, 16, Mdf2Profile::Ggr); }, "same-width GGR layout");
    reject([&] { return read_legacy_materials(data, StaticProfile::Re3Legacy); }, "RE3 legacy read");
    reject([&] { return write_re3_mdf2_parameter(data, 13, "", "X", 0, 1.0f); }, "RE3 legacy edit");
}

void exercise(const Mdf2Route& route)
{
    const auto version = route.suffix;
    const auto stride = route.row_size;
    const auto profile = route.profile;
    check(route.inspection_only() && reclone::resource::find_mdf2_route(route.name) == &route &&
          reclone::resource::find_mdf2_route(profile) == &route, "route");
    const auto inspect = [&](std::span<const std::byte> bytes) { return inspect_mdf2(bytes, version, profile); };
    const auto pairs = version < 19 ? 0u : version < 31 ? 1u : 2u;
    const auto data = fixture(stride, pairs);
    const auto doc = inspect(data);
    check(doc.suffix == version && doc.profile == profile && doc.size == data.size() && doc.revision == 1,
          "inspection header");
    const auto& row = doc.rows.at(0);
    const auto& material = doc.materials.at(0);
    check(material.name_hash == 0x87654321 && material.shader_type == 0x80000007 &&
          material.flags == 0xf0000005, "raw material words");
    check(row.re7_unknown.has_value() == (version == 6) && (!row.re7_unknown || *row.re7_unknown == opaque),
          "RE7 unknown word");
    check(row.flags2.has_value() == (stride == 108) && (!row.flags2 || *row.flags2 == opaque), "extra flags");
    check(row.parameter_value_count.has_value() == (stride == 104) &&
          (!row.parameter_value_count || *row.parameter_value_count == 4), "reserved slots");
    const auto& shader = row.shader_fields();
    check(shader.has_value() == (version >= 31), "shader fields");
    if (shader)
        check(shader->bake_count == 11 && shader->flags_b == 0x80000091 && !shader->shader_lods &&
              !shader->lod_redirect && shader->lod_redirects.empty(), "zero LOD directory");
    check(row.texture_table == 16 + stride && row.property_table == row.texture_table + (version == 6 ? 24 : 32),
          "packed descriptor tables");
    check(row.textures.at(0).locked == (version == 6 ? 0 : -17) &&
          row.properties.at(0).component_locked == (version == 6 ? 0 : 0x8001), "locks");
    check(row.gpbf.size() == pairs && row.gpbf_offset == (pairs ? row.property_table + 24 : 0), "GPBF");
    if (pairs) check(row.gpbf.back().words[0] == 0xdeadbeef && row.gpbf.back().path == "P", "GPBF words");
    const auto& values = material.parameters.at("X");
    check(row.value_offset % 4 == 2 && values.size() == 2 && std::bit_cast<U32>(values[0]) == 0x80000000 &&
          values[1] == 2.0f, "packed values");
    // Neither a GPBF directory nor a nonzero lock should be needed to reject
    // a semantic read. First establish that these exact bytes inspect cleanly.
    auto plain = fixture(stride, 0);
    if (version >= 13)
    {
        reclone::core::BinaryWriter w(plain);
        w.seek(16 + stride + 24);
        w.write_u32(0);
        w.seek(16 + stride + 32 + 22);
        w.write_u16(0);
    }
    check(inspect(plain).rows.at(0).gpbf.empty(), "empty GPBF directory");
    reject([&] { return read_mdf2_materials(plain, version, profile); }, "semantic read");
    reject([&] { return inspect_mdf2(data, version + 1, profile); }, "suffix mismatch");
    for (std::size_t end = 0; end < data.size(); ++end)
        reject([&] { return inspect(std::span(data).first(end)); }, "strict prefix");
    if (version == 6)
    {
        const auto large = inspect(fixture(stride, 0, 65536));
        const auto& prop = large.rows.at(0).properties.at(0);
        check(prop.relative_offset == 65536 && !prop.component_locked &&
              large.materials.at(0).parameters.at("X").at(1) == 2, "full RE7 offset without a lock");
    }
    if (version >= 19 && version < 31)
        reject([&] { return inspect(fixture(stride, 2)); }, "second GPBF pair");
    if (version == 51)
        reject([&] { return inspect(fixture(stride == 104 ? 108 : 104, pairs)); }, "other .51 row width");
}
} // namespace

int main()
{
    resistance_empty_name();
    const auto& routes = reclone::resource::packed_mdf2_routes;
    check(std::size(routes) == 28, "packed profile count");
    for (const auto& route : routes)
    {
        try { exercise(route); }
        catch (const std::exception& e) { throw std::logic_error(std::string(route.name) + ": " + e.what()); }
    }
}
