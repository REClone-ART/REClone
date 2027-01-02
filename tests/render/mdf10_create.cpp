#include "reclone/render/mdf10_create.hpp"
#include "reclone/render/mdf2.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using Profile = reclone::resource::Mdf2Profile;
using Rows = std::vector<Mdf10Material>;

void check(bool valid)
{
    if (!valid) throw std::logic_error("Incorrect MDF2.10 creation");
}

void reject(const Rows& rows, Profile profile = Profile::Re2Legacy)
{
    try { (void)create_mdf10(rows, profile); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Unexpected MDF2.10 creation");
}

void verify(Profile profile)
{
    const Rows input{
        {"A", "M.mmtr", 0x80000007, 0xffffffff, {{"Color", "Map.tex"}},
         {{"Tint", {-0.0f, std::bit_cast<float>(std::uint32_t{1}), 1.25f}}, {"Gain", {2, 3}}}},
        {"B", "M.mmtr", 0, 0, {}, {{"Tint", {4}}}}
    };
    const auto file = create_mdf10(input, profile);
    check(file.size() == 382 && file == create_mdf10(input, profile));
    const auto layout = inspect_mdf2(file, 10, profile);
    const auto& a = layout.rows.at(0);
    const auto& b = layout.rows.at(1);
    check(a.name_offset == 240 && b.name_offset == 258 && a.master_offset == 244 && b.master_offset == 244);
    check(a.texture_table == 144 && b.texture_table == 168 && b.textures.empty());
    check(a.property_table == 168 && b.property_table == 216);
    check(a.value_offset == 334 && a.value_size == 32 && b.value_offset == 366 && b.value_size == 16);
    check(a.textures.at(0).hashes == std::array{0x9774a64au, 0x430bc704u});
    check(a.properties.at(0).hashes == std::array{0x0097ed3du, 0xe35adaa2u});
    check(b.properties.at(0).name_offset == 304 && a.properties.at(1).relative_offset == 12);
    check(std::all_of(file.begin() + 354, file.begin() + 366, [](auto v) { return v == std::byte{}; }));
    const auto rows = read_mdf2_materials(file, 10, profile);
    check(rows.at(0).name_hash == 0x7cce0caa && rows.at(1).name_hash == 0x7d679265);
    check(rows[0].shader_type == 0x80000007 && rows[0].flags == 0xffffffff);
    const auto& tint = rows[0].parameters.at("Tint");
    check(std::bit_cast<std::uint32_t>(tint.at(0)) == 0x80000000 && std::bit_cast<std::uint32_t>(tint.at(1)) == 1);
    const auto game = profile == Profile::Re2Legacy ? StaticProfile::Re2Legacy : StaticProfile::Dmc5Legacy;
    const auto changed = write_legacy_mdf2_parameter(file, 10, game, "B", "Tint", 0, 5);
    check(changed != file && write_legacy_mdf2_parameter(changed, 10, game, "B", "Tint", 0, 4) == file);
}
} // namespace

int main()
{
    verify(Profile::Re2Legacy);
    verify(Profile::Dmc5Legacy);
    reject({});
    const Mdf10Material one{"M", "x.mmtr", 0, 0, {}, {{"V", {1}}}};
    reject({one}, Profile::Re3Legacy);
    reject({one}, Profile::Re3Rt);
    reject({one, one});
    reject(Rows(256, one));
    for (auto v : {std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
        reject({{"M", "x.mmtr", 0, 0, {}, {{"V", {v}}}}});
    Rows many;
    for (int i = 0; i < 8; ++i)
    {
        auto row = one;
        row.name += std::to_string(i);
        row.properties.clear();
        for (int p = 0; p < 1024; ++p) row.properties.push_back({std::to_string(p), {1, 2, 3, 4}});
        many.push_back(std::move(row));
    }
    const auto large = create_mdf10(many, Profile::Re2Legacy);
    check(inspect_mdf2(large, 10, Profile::Re2Legacy).rows.back().value_offset > 65535);
    many.back().textures.push_back({"T", "a.tex"});
    reject(many);
    many.back().textures.clear();
    for (auto& m : many)
        for (auto& p : m.properties) p.name.resize(1023, 'X');
    reject(many);
}
