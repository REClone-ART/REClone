#include "reclone/core/binary_writer.hpp"
#include "reclone/render/mdf2.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using namespace reclone::render;
using reclone::resource::Mdf2Profile;
using File = std::vector<std::byte>;
using U32 = std::uint32_t;
constexpr U32 values = 206; // Even, but not four-byte aligned.

void check(bool valid, const char* message)
{
    if (!valid) throw std::logic_error(message);
}

template<class F> void reject(F attempt)
{
    try { (void)attempt(); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Unexpected MDF2.10 acceptance");
}

void words(File& data, U32 offset, std::initializer_list<U32> fields)
{
    reclone::core::BinaryWriter writer{data};
    writer.seek(offset);
    for (auto field : fields) writer.write_u32(field);
}

// One 24-byte texture followed by two count-first property descriptors.
// The field at +22 of the first property belongs to the relative offset.
File fixture(U32 relative)
{
    File data(values + relative + 8);
    words(data, 0, {0x0046444d, 0x00010001, 0, 0});
    words(data, 16, {152,0,0xdeadbeef,relative+8,2,1,7,0x80000005,104,0,80,0,values,0,156,0});
    words(data, 80, {170,0,0x81000000,3,178,0});
    words(data, 104, {190,0,0x80000001,2,2,relative, 196,0,4,5,1,0});
    using namespace std::string_view_literals;
    reclone::core::BinaryWriter writer{data};
    writer.seek(152);
    writer.write_utf16(u"A\0M.mmtr\0Map\0T.tex\0Hi\0Low\0"sv);
    words(data, values, {0x3f800000});
    words(data, values + relative, {0x80000000, 0x00000001});
    return data;
}

void inspect(Mdf2Profile profile, StaticProfile legacy)
{
    const auto& layout = static_layout(legacy);
    const auto* route = reclone::resource::find_mdf2_route(profile);
    check(route && route->legacy_static() && !route->inspection_only() && route->row_size == 64 &&
          route->suffix == layout.mdf && route->game == layout.game, "Inconsistent legacy route");
    const bool re2 = profile == Mdf2Profile::Re2Legacy;
    constexpr U32 high = 0x10004;
    auto data = fixture(high);
    const auto doc = inspect_mdf2(data, 10, profile);
    const auto summary = read_mdf2_materials(data, 10, profile);
    const auto old = read_legacy_materials(data, legacy);
    auto expected = data;
    words(expected, values + high + 4, {0xbf800000});
    check(write_legacy_mdf2_parameter(data, 10, legacy, "A", "Hi", 1, -1.0f) == expected,
          "Edit missed the full-width offset");
    std::ranges::fill(data, std::byte{}); // The report owns its strings and values.
    check(doc.profile == profile && doc.suffix == 10 && doc.revision == 1 && doc.size == expected.size() &&
          doc.materials.size() == 1 && doc.rows.size() == 1 && doc.key_candidates.empty(), "Layout identity");
    const auto& material = doc.materials.at(0);
    check(material.name == "A" && material.name_hash == 0xdeadbeef && material.shader_type == 7 &&
          material.flags == 0x80000005, "Material identity");
    check(material.master == (re2 ? "natives/x64/m.mmtr.1808160001" : "natives/x64/m.mmtr.1808168797") &&
          material.textures.at("Map") == (re2 ? "natives/x64/t.tex.10" : "natives/x64/t.tex.11"),
          "Wrong profile dependencies");
    for (const auto* row : {&summary.at(0), &old.at(0)})
        check(row->master == material.master && row->textures == material.textures &&
              row->parameters == material.parameters, "Ordinary read disagrees");
    const auto& row = doc.rows.at(0);
    const auto& slot = row.textures.at(0);
    check(row.offset == 16 && row.texture_table == 80 && row.property_table == 104 &&
          row.value_offset == values && row.value_size == high + 8 && row.gpbf.empty() &&
          slot.offset == 80 && slot.hashes[0] == 0x81000000 && slot.path == "T.tex" && !slot.locked,
          "Wrong descriptor stride");
    const auto& field = row.properties.at(0);
    const auto& components = material.parameters.at(field.name);
    check(field.name == "Hi" && field.offset == 104 && field.relative_offset == high &&
          !field.component_locked && row.properties.at(1).relative_offset == 0 && components.size() == 2 &&
          std::bit_cast<U32>(components.at(0)) == 0x80000000 && std::bit_cast<U32>(components.at(1)) == 1,
          "Property offset, order or bit pattern changed");

    auto small = fixture(4);
    for (std::size_t n = 0; n < small.size(); ++n)
        reject([&] { return inspect_mdf2(std::span(small).first(n), 10, profile); });
    for (auto suffix : {6u, 13u, 21u, 31u})
    {
        reject([&] { return inspect_mdf2(small, suffix, profile); });
        reject([&] { return read_mdf2_materials(small, suffix, profile); });
    }
    words(small, 120, {0x10002, 4});
    reject([&] { return inspect_mdf2(small, 10, profile); });
    words(small, 120, {2, high}); // Low half alone would fit.
    reject([&] { return inspect_mdf2(small, 10, profile); });
}
} // namespace

int main()
{
    inspect(Mdf2Profile::Re2Legacy, StaticProfile::Re2Legacy);
    inspect(Mdf2Profile::Dmc5Legacy, StaticProfile::Dmc5Legacy);
}
