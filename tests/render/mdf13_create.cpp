#include "reclone/render/legacy_mdf2_create.hpp"
#include "reclone/render/mdf2.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <vector>

namespace
{
using namespace reclone::render;
using Profile = reclone::resource::Mdf2Profile;
using Rows = std::vector<LegacyMdfMaterial>;
using File = std::vector<std::byte>;
using U32 = std::uint32_t;
constexpr auto legacy = Profile::Re3Legacy;

void check(bool valid, const char* message)
{
    if (!valid) throw std::logic_error(message);
}

// Check the physical little-endian words independently of the layout reader.
void words(const File& file, std::size_t offset, std::initializer_list<U32> expected)
{
    for (U32 word : expected)
        for (unsigned bit = 0; bit < 32; bit += 8)
            check(file.at(offset++) == static_cast<std::byte>((word >> bit) & 255), "MDF2.13 word mismatch");
}

void reject(const Rows& rows, Profile profile = legacy)
{
    try { (void)create_mdf13(rows, profile); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Invalid MDF2.13 creation accepted");
}

void ordered_rows()
{
    const Rows input{
        {"Z", "P.mmtr", 0x80000007, 0xffffffff, {}, {{"Scale", {-0.0f, std::bit_cast<float>(U32{1})}}}},
        {"A", "P.mmtr", 3, 5, {{"Scale", "D.tex"}, {"X", "B.rtex"}},
         {{"X", {1, 2, 3}}, {"Scale", {4, std::numeric_limits<float>::max()}}}}
    };
    const auto file = create_mdf13(input, legacy);
    check(file.size() == 434 && create_mdf13(input, legacy) == file, "Unexpected MDF2.13 extent or unstable output");
    words(file, 0, {0x0046444d, 0x00020001, 0, 0});
    words(file, 16, {280, 0, 0x7c28e679, 16, 1, 0, 0x80000007, 0xffffffff, 208, 0, 144, 0, 386, 0, 284, 0});
    words(file, 80, {298, 0, 0x7cce0caa, 32, 2, 2, 3, 5, 232, 0, 144, 0, 402, 0, 284, 0});
    // Both texture tails are zero. The first row has no textures and points at the second row's table.
    words(file, 144, {316, 0, 0xec62ac31, 0x311e04b5, 328, 0, 0, 0});
    words(file, 176, {340, 0, 0x0fd8e274, 0x82e06e10, 344, 0, 0, 0});
    // Relative byte offset precedes the 16-bit count and its zero extension.
    words(file, 208, {316, 0, 0xec62ac31, 0x311e04b5, 0, 2});
    words(file, 232, {340, 0, 0x0fd8e274, 0x82e06e10, 0, 3});
    words(file, 256, {316, 0, 0xec62ac31, 0x311e04b5, 12, 2});
    std::size_t cursor = 280;
    for (char c : "Z\0P.mmtr\0A\0P.mmtr\0Scale\0D.tex\0X\0B.rtex\0Scale\0X\0Scale")
        check(file.at(cursor++) == static_cast<std::byte>(c) && file.at(cursor++) == std::byte{},
              "Incorrect UTF-16LE pool or missing physical duplicate");
    check(cursor == 386, "Unexpected string pool extent");
    words(file, 386, {0x80000000, 1, 0, 0});
    words(file, 402, {0x3f800000, 0x40000000, 0x40400000, 0x40800000, 0x7f7fffff, 0, 0, 0});

    const auto rows = read_mdf2_materials(file, 13, legacy);
    check(rows.at(1).textures.at("X") == "natives/stm/b.rtex.4" &&
          rows.at(1).textures.at("Scale") == "natives/stm/d.tex.190820018", "Wrong RE3 dependencies");
    const auto changed = write_re3_mdf2_parameter(file, 13, "A", "Scale", 1, -0.0f);
    words(changed, 418, {0x80000000});
    check(write_re3_mdf2_parameter(changed, 13, "A", "Scale", 1, std::numeric_limits<float>::max()) == file,
          "MDF2.13 edit did not restore the original bytes");
}

void propertyless()
{
    // Even identical strings must occupy adjacent, separately addressed slots.
    const Rows empty{{"P.mmtr", "P.mmtr", 9, 0x80000000, {}, {}}};
    const auto file = create_mdf13(empty, legacy);
    check(file.size() == 108, "Propertyless MDF2.13 must end at the master terminator");
    words(file, 16, {80, 0, 0x200b07c4, 0, 0, 0, 9, 0x80000000, 80, 0, 80, 0, 108, 0, 94, 0});
    const auto doc = inspect_mdf2(file, 13, legacy);
    check(doc.materials.at(0).name == "P.mmtr" && doc.rows.at(0).master_path == "P.mmtr",
          "Propertyless strings changed");
    const Rows other{{"M", "P.mmtr", 0, 0, {}, {}}};
    const auto unaligned = create_mdf13(other, legacy);
    check(unaligned.size() == 98, "Unexpected padding after the master terminator");
    words(unaligned, 64, {98, 0, 84, 0});
    reject({empty.front(), other.front()});
    reject({empty.front(), {"M", "P.mmtr", 0, 0, {}, {{"V", {1}}}}});
    reject({{"M", "P.mmtr", 0, 0, {{"T", "D.tex"}}, {}}});
}
} // namespace

int main()
{
    ordered_rows();
    propertyless();
    const LegacyMdfMaterial row{"M", "P.mmtr", 0, 0, {{"T", "D.tex"}}, {{"V", {1}}}};
    for (auto profile : {Profile::Resistance, Profile::Re3Rt, Profile::Re2Legacy, Profile::Dmc5Legacy})
        reject({row}, profile);
    reject({});
    reject({row, row});
    reject({{"M", "P.mmtr", 0, 0, {{"T", "D.tex"}, {"T", "E.tex"}}, row.properties}});
    reject({{"M", "P.mmtr", 0, 0, {}, {{"V", {1}}, {"V", {2}}}}});
    reject({{"M", "P.mmtr", 0, 0, {}, {{"V", {std::numeric_limits<float>::quiet_NaN()}}}}});
}
