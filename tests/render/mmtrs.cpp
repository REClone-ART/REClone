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
} // namespace

int main()
{
    const auto data = fixture();
    for (auto version : {old_version, new_version})
    {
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
