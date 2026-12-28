#include "reclone/core/binary_writer.hpp"
#include "reclone/render/mdf2.hpp"
#include "reclone/render/mmtrs.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
using namespace reclone::render;
using reclone::resource::Mdf2Profile;
using File = std::vector<std::byte>;
constexpr auto profile = Mdf2Profile::Sf6Reasy;
constexpr auto old_version = 221102761u;
constexpr auto new_version = 250109895u;

void check(bool valid)
{
    if (!valid) throw std::logic_error("SF6 MMTRS regression");
}

template<class F> void reject(F attempt)
{
    try { (void)attempt(); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Unexpected MMTRS acceptance");
}

File fixture()
{
    File bytes(164);
    reclone::core::BinaryWriter w(bytes);
    w.write_u32(4);
    w.write_u32(0);
    for (auto pos : {40u, 72u, 40u, 134u}) w.write_u64(pos);
    for (std::u16string_view text : {u"Probe/High.mmtr", u"Probe/Mid.mmtr", u"Probe/High.mmtr", u"Probe/Low.mmtr"})
    {
        w.write_utf16(text);
        w.write_u16(0);
    }
    check(w.eof());
    return bytes;
}

File repeated(std::uint32_t count, std::u16string_view text = u"A.mmtr")
{
    File bytes(8 + count * (8 + 2 * (text.size() + 1)));
    reclone::core::BinaryWriter w(bytes);
    w.write_u32(count);
    w.write_u32(0);
    for (std::uint32_t i = 0; i < count; ++i) w.write_u64(8 + 8 * count);
    for (std::uint32_t i = 0; i < count; ++i)
    {
        w.write_utf16(text);
        w.write_u16(0);
    }
    return bytes;
}

MmtrsFamily read(std::span<const std::byte> bytes)
{
    return inspect_mmtrs(bytes, old_version, profile);
}

void check_material(const MmtrsFamily& family, const File& data)
{
    // Hold the inspected row shape constant to isolate the profile gate.
    // The CLI regression also exercises the complete packed MDF reader.
    Mdf2Inspection file{};
    file.suffix = 31;
    file.revision = 1;
    file.profile = profile;
    auto& material = file.materials.emplace_back();
    material.mdf_index = 0;
    material.master = "natives/stm/library/main.mmtrs";
    auto& row = file.rows.emplace_back();
    row.master_path = "Library\\Main.mmtrs";
    auto& fields = row.sf6.emplace();
    fields.shader_lods = 4;
    fields.lod_redirects.resize(4);
    const auto key = "NATIVES\\STM\\Library\\MAIN.mmtrs." + std::to_string(family.suffix);
    const auto validate = [&] { validate_mmtrs_material(family, key, file, 0); };
    validate();
    const auto reject_other_profiles = [&](const auto& routes) {
        for (const auto& route : routes)
        {
            if (route.profile == profile) continue;
            file.profile = route.profile;
            reject(validate);
            reject([&] { return inspect_mmtrs(data, family.suffix, route.profile); });
        }
    };
    reject_other_profiles(reclone::resource::mdf2_routes);
    reject_other_profiles(reclone::resource::packed_mdf2_routes);
    file.profile = profile;
    const auto other = family.suffix == old_version ? new_version : old_version;
    reject([&] { validate_mmtrs_material(family, material.master + "." + std::to_string(other), file, 0); });
    reject([&] { validate_mmtrs_material(family, "Main.mmtrs." + std::to_string(family.suffix), file, 0); });
    fields.shader_lods = 3;
    reject(validate);
    fields.shader_lods = 4;
    fields.lod_redirects.pop_back();
    reject(validate);
}

// Isolate comparison from the two readers. The CLI controls also exercise
// the corresponding MDF and MMTR byte streams through a mounted directory.
Mdf2Inspection direct_row()
{
    Mdf2Inspection file{};
    file.suffix = 31;
    file.revision = 1;
    file.profile = profile;
    file.materials.resize(2);
    file.rows.resize(2);
    auto& material = file.materials[1];
    material.mdf_index = 1;
    material.master = "natives/stm/probe/high.mmtr";
    material.parameters = {{"X", {1.0f}}, {"Y", {2.0f, 3.0f, 4.0f, 5.0f}}};
    auto& row = file.rows[1];
    row.master_path = "Probe\\High.mmtr";
    row.value_offset = 514;
    row.value_size = 20;
    row.properties.emplace_back().name = "X";
    row.properties.emplace_back().name = "Y";
    row.properties.back().relative_offset = 4;
    row.textures.emplace_back().name = "Mask";
    row.gpbf_counts = {1, 1};
    row.gpbf.emplace_back().name = "V";
    row.sf6.emplace();
    return file;
}

reclone::resource::Sf6MasterMaterial declarations(std::uint32_t version)
{
    using reclone::resource::Sf6ResourceKind;
    reclone::resource::Sf6MasterMaterial member{};
    member.suffix = version;
    auto& items = member.targets[0].emplace_back().declarations;
    auto& cb = items.emplace_back();
    cb.kind = Sf6ResourceKind::ConstantBuffer;
    cb.name = "UserMaterial";
    cb.byte_size = 20;
    cb.variables = {{840, 912, "X", 0, 0, 4, 4}, {856, 914, "y", 0, 4, 16, 16}};
    auto& buffer = items.emplace_back();
    buffer.kind = Sf6ResourceKind::ShaderResource;
    buffer.name = "V";
    buffer.type = 0x80;
    auto& texture = items.emplace_back();
    texture.kind = Sf6ResourceKind::ShaderResource;
    texture.name = "Mask";
    texture.type = 2;
    member.targets[1] = member.targets[0];
    member.targets[2] = member.targets[0];
    return member;
}

void check_direct(std::uint32_t version)
{
    auto file = direct_row();
    auto& row = file.rows[1];
    const auto member = declarations(version);
    const auto key = "NATIVES\\STM\\Probe\\HIGH.mmtr." + std::to_string(version);
    const auto compare = [&] { return compare_sf6_direct(file, 1, member, key); };
    validate_sf6_direct_material(file, 1);
    for (auto bake : {0u, 1u, 7u})
    {
        row.sf6->bake_count = bake;
        const auto report = compare();
        check(report.parameter_size_checked && report.parameters.size() == 2);
        check(report.parameters[0].match == Sf6Match::Exact && report.parameters[0].byte_offset == 0);
        const auto& y = report.parameters[1];
        check(y.match == Sf6Match::CaseFolded && y.byte_offset == 4 && y.byte_size == 16);
        check(report.descriptors.size() == 2 && report.allocation_size == 32);
        const auto& tex = report.descriptors[0];
        const auto& gpu = report.descriptors[1];
        check(!tex.gpu_buffer && tex.name == "Mask" && tex.byte_offset == 20 && tex.type == std::uint8_t{2});
        check(gpu.gpu_buffer && gpu.name == "V" && gpu.byte_offset == 24 && gpu.type == std::uint8_t{128});
        check(bake ? report.baked_offset == 28u : !report.baked_offset);
    }

    // Keep the same slots and bake count. Only the family pads before the slots.
    auto redirected = file;
    redirected.materials[1].master = "natives/stm/a.mmtrs";
    redirected.rows[1].master_path = "A.mmtrs";
    auto& fields = *redirected.rows[1].sf6;
    fields.shader_lods = 1;
    fields.lod_redirect = 534;
    fields.lod_redirects.push_back({534, 550, 558, {0}, {0}});
    const auto family = read(repeated(1, u"Probe/High.mmtr"));
    const auto level = compare_sf6_member(family, "A.mmtrs.221102761", redirected, 1, 0, member, key);
    check(level.descriptors.at(0).byte_offset == 32 && level.descriptors.at(1).byte_offset == 36);
    check(level.baked_offset == 40u && level.allocation_size == 48);

    row.textures.emplace_back().name = "Alpha";
    row.gpbf_counts = {2, 2};
    row.gpbf.emplace_back().name = "B";
    const auto all = compare();
    check(all.descriptors.size() == 4 && all.descriptors[1].name == "Alpha" && all.descriptors[1].index == 1);
    check(all.descriptors[2].name == "V" && all.descriptors[2].index == 0 && all.descriptors[2].byte_offset == 28);
    check(all.descriptors[3].name == "B" && all.descriptors[3].match == Sf6Match::Unobserved);
    check(all.baked_offset == 36u && all.allocation_size == 48);
    row.textures.clear();
    row.gpbf_counts = {};
    row.gpbf.clear();
    check(compare().baked_offset == 20u);
    row.sf6->bake_count = 0;
    const auto empty = compare();
    check(empty.descriptors.empty() && !empty.baked_offset && empty.allocation_size == 32);
}

void check_direct_rejections()
{
    const auto file = direct_row();
    const auto member = declarations(old_version);
    constexpr auto key = "Probe/High.mmtr.221102761";
    for (const auto wrong : {"High.mmtr.221102761", "Other/High.mmtr.221102761",
                             "Probe/High.mmtr", "Probe/High.mmtr.250109895"})
        reject([&] { return compare_sf6_direct(file, 1, member, wrong); });
    reject([&] { return compare_sf6_direct(file, 1, declarations(220720447), "Probe/High.mmtr.220720447"); });
    reject([&] { return compare_sf6_direct(file, 2, member, key); });

    const auto invalid = [&](auto change) {
        auto copy = file;
        change(copy);
        reject([&] { validate_sf6_direct_material(copy, 1); });
    };
    invalid([](auto& f) { f.profile = Mdf2Profile::Sf6Viewer; });
    invalid([](auto& f) { f.profile = Mdf2Profile::Exoprimal; });
    invalid([](auto& f) { f.suffix = 21; });
    invalid([](auto& f) { f.revision = 2; });
    invalid([](auto& f) { f.materials[1].mdf_index = 0; });
    invalid([](auto& f) { f.rows[1].master_path = "Other/High.mmtr"; });
    invalid([](auto& f) { f.materials[1].master += "s"; f.rows[1].master_path += "s"; });
    invalid([](auto& f) { f.rows[1].sf6.reset(); });
    invalid([](auto& f) { f.rows[1].sf6->shader_lods = 1; });
    invalid([](auto& f) { f.rows[1].sf6->lod_redirect = 534; });
    invalid([](auto& f) { f.rows[1].sf6->lod_redirects.emplace_back(); });

    auto missing = file;
    missing.materials[1].parameters.erase("X");
    reject([&] { return compare_sf6_direct(missing, 1, member, key); });

    auto bad = member;
    const auto compare = [&] { return compare_sf6_direct(file, 1, bad, key); };
    for (auto& target : bad.targets)
        target[0].declarations[0].variables[1].byte_offset = 0;
    reject(compare);
    bad = member;
    bad.targets[2][0].declarations[2].type = 3;
    reject(compare);
}
} // namespace

int main()
{
    check_direct_rejections();
    const auto data = fixture();
    for (auto version : {old_version, new_version})
    {
        check_direct(version);
        const auto family = inspect_mmtrs(data, version, profile);
        check(family.size == 164 && family.suffix == version && family.members.size() == 4);
        const auto& member = family.members.at(2);
        check(member.pointer_offset == 24 && member.path_offset == 40 && member.copy_offset == 102);
        check(member.path == "Probe/High.mmtr" && member.key == "natives/stm/probe/high.mmtr");
        check(member.candidates == std::vector<std::string>{
            "natives/stm/probe/high.mmtr.221102761", "natives/stm/probe/high.mmtr.250109895"});
        check(family.members[3].path_offset == 134 && family.members[3].path == "Probe/Low.mmtr");
        check_material(family, data);
    }
    for (auto version : {0u, 31u, 220720447u, 240906211u, 250206176u, 0xffffffffu})
        reject([&] { return inspect_mmtrs(data, version, profile); });

    for (std::size_t n = 0; n < data.size(); ++n)
        reject([&] { return read(std::span(data).first(n)); });
    for (std::size_t i = 0; i < 40; ++i)
        for (unsigned bit = 0; bit < 8; ++bit)
        {
            auto bad = data;
            bad[i] ^= std::byte(1u << bit);
            reject([&] { return read(bad); });
        }
    for (std::size_t i : {102u, 103u, 132u, 163u})
    {
        auto bad = data;
        bad[i] = std::byte{1};
        reject([&] { return read(bad); });
    }
    auto bad = data;
    bad[24] = std::byte{102}; // The later copy is present but is never the pointer target.
    reject([&] { return read(bad); });
    // Case variants have the same normalized key but require separate pointers.
    bad[102] = std::byte{'p'};
    const auto variant = read(bad);
    check(variant.members[2].key == variant.members[0].key && variant.members[2].path_offset == 102);
    bad[24] = std::byte{40};
    reject([&] { return read(bad); });
    for (auto high : {std::byte{0xd8}, std::byte{0xdc}})
    {
        bad = data;
        bad[73] = high; // Isolated UTF-16 surrogate in the second path.
        reject([&] { return read(bad); });
    }
    bad = data;
    bad.push_back(std::byte{});
    reject([&] { return read(bad); });

    check(read(repeated(8192)).members.at(8191).path_offset == 65544);
    reject([] { return read(repeated(8193)); });
    for (const auto invalid : {u"", u"t.mmtrs", u"t.mmtr.221102761", u".mmtr", u"a/.mmtr",
             u"a//b.mmtr", u"a\\/b.mmtr", u"a/./b.mmtr", u"a/../b.mmtr", u"natives/x64/a.mmtr",
             u"c:/a.mmtr", u"/abs.mmtr", u"\u00e4.mmtr", u"bad*.mmtr"})
        reject([&] { return read(repeated(1, invalid)); });
    auto path = std::u16string(997, u'A') + u".MMTR";
    check(read(repeated(1, path)).members[0].candidates.back().size() == 1024);
    reject([&] { return read(repeated(1, u"A" + path)); });
    check(data == fixture());
}
