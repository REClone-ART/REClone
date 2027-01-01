#include "reclone/render/mdf2.hpp"
#include "reclone/render/re2_static_model.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;
using Bytes = std::span<const std::byte>;
using U32 = std::uint32_t;
constexpr U32 values = 448;
constexpr U32 one = 0x3f800000;
constexpr auto legacy = reclone::resource::Mdf2Profile::Re3Legacy;

void check(bool valid, const char* message)
{
    if (!valid) throw std::logic_error(message);
}

void words(File& data, std::size_t offset, std::initializer_list<U32> fields)
{
    for (U32 word : fields)
        for (unsigned bit = 0; bit < 32; bit += 8)
            data.at(offset++) = static_cast<std::byte>((word >> bit) & 255);
}

// Two materials share all string pointers except their names. Both lists
// put the higher offset first. Some gaps deliberately look like NaNs.
File fixture()
{
    File data(values + 64);
    U32 cursor = 304;
    const auto text = [&](std::string_view name) {
        const auto start = cursor;
        for (char c : name) { data.at(cursor) = static_cast<std::byte>(c); cursor += 2; }
        cursor += 2;
        return start;
    };
    const auto steel = text("Steel"), stone = text("Stone");
    const auto master = text("Library/Surface.mmtr"), slot = text("ColorMap");
    const auto path = text("Paint/Color.tex"), tint = text("ZTint"), alpha = text("Alpha");
    check(cursor <= values, "Fixture string overflow");
    words(data, 0, {0x0046444d, 0x00020001, 0, 0});
    words(data, 16, {steel,0,17,32,2,1,3,0xdeadbeef,208,0,144,0,values,0,master,0});
    words(data, 80, {stone,0,18,32,2,1,2,0x12345678,256,0,176,0,values+32,0,master,0});
    for (auto offset : {144u,176u}) words(data, offset, {slot,0,101,102,path,0,0,0});
    words(data, 208, {tint,0,201,202,16,3, alpha,0,203,204,4,1});
    words(data, 256, {tint,0,201,202,16,4, alpha,0,203,204,8,2});
    std::fill(data.begin() + values, data.end(), std::byte{255});
    words(data, values + 4, {0});
    words(data, values + 16, {one,one,one});
    words(data, values + 40, {one,one,one,one,one,one});
    return data;
}

void reject(Bytes data, U32 suffix = 13, std::string_view material = "Steel",
            std::string_view property = "ZTint", U32 index = 1, float value = 2.0f)
{
    const File before(data.begin(), data.end());
    bool failed = false;
    try { (void)write_re3_mdf2_parameter(data, suffix, material, property, index, value); }
    catch (const std::runtime_error&) { failed = true; }
    catch (const std::invalid_argument&) { failed = true; }
    check(std::ranges::equal(data, before), "Rejected edit changed the source");
    check(failed, "Invalid MDF2.13 edit accepted");
}

void reject_layout(Bytes bytes, U32 suffix = 13)
{
    try { (void)inspect_mdf2(bytes, suffix, legacy); }
    catch (const std::runtime_error&) { return; }
    catch (const std::invalid_argument&) { return; }
    throw std::logic_error("Invalid RE3 legacy layout accepted");
}

void inspection(const File& original)
{
    auto data = original;
    words(data, 248, {16, 3}); // Exact alias under two distinct names.
    words(data, values + 16, {0x80000000u});
    reject(data);
    const auto doc = inspect_mdf2(data, 13, legacy);
    std::ranges::fill(data, std::byte{}); // The report owns all labels and values.
    check(doc.profile == legacy && doc.suffix == 13 && doc.revision == 1 &&
          doc.size == original.size() && doc.rows.size() == 2 && doc.key_candidates.empty(),
          "Unexpected layout identity");
    const auto& row = doc.rows.at(0);
    const auto& other = doc.rows.at(1);
    check(row.offset == 16 && other.offset == 80 && row.name_offset == 304 &&
          row.master_offset == other.master_offset && row.master_path == "Library/Surface.mmtr",
          "Invalid material offsets");
    const auto& slot = row.textures.at(0);
    check(row.texture_table == 144 && slot.offset == 144 && slot.hashes[0] == 101 &&
          slot.hashes[1] == 102 && slot.path_offset == other.textures.at(0).path_offset &&
          slot.path == "Paint/Color.tex", "Invalid texture record");
    check(row.property_table == 208 && row.value_offset == values && row.value_size == 32 &&
          row.properties.at(0).name == "ZTint" && row.properties.at(1).name == "Alpha" &&
          row.properties.at(1).offset == 232 && row.properties.at(1).hashes[1] == 204,
          "Invalid physical property order");
    const auto& semantic = doc.materials.at(0);
    check(semantic.name_hash == 17 && semantic.shader_type == 3 && semantic.flags == 0xdeadbeef,
          "Missing material words");
    for (const auto& field : row.properties)
        check(field.relative_offset == 16 &&
              std::bit_cast<U32>(semantic.parameters.at(field.name).at(0)) == 0x80000000u,
              "Shared component bits lost");
    for (const auto suffix : {10u, 19u, 21u, 31u}) reject_layout(original, suffix);
    for (std::size_t n = 0; n < original.size(); ++n) reject_layout(Bytes(original).first(n));
}

void propertyless()
{
    File data(80);
    const auto append = [&](std::string_view text) {
        for (char c : text) data.insert(data.end(), {static_cast<std::byte>(c), std::byte{}});
        data.insert(data.end(), 2, std::byte{});
    };
    append("Stone");
    const auto master = static_cast<U32>(data.size());
    append("Library/Surface.mmtr");
    const auto end = static_cast<U32>(data.size());
    words(data, 0, {0x0046444d, 0x00010001});
    words(data, 16, {80,0,0xdeadbeef,0,0,0,3,0x80000001,80,0,80,0,end,0,master,0});
    const auto rows = read_legacy_materials(data, StaticProfile::Re3Legacy);
    check(rows.size() == 1, "Expected a single material");
    const auto& row = rows.front();
    check(row.mdf_index == 0 && row.name == "Stone" && row.name_hash == 0xdeadbeef &&
          row.shader_type == 3 && row.flags == 0x80000001, "Propertyless row changed");
    check(row.master == "natives/stm/library/surface.mmtr.1905100741" &&
          row.textures.empty() && row.parameters.empty(), "Unexpected propertyless bindings");
    const auto doc = inspect_mdf2(data, 13, legacy);
    check(doc.rows.at(0).value_offset == end && doc.rows.at(0).value_size == 0 &&
          doc.rows.at(0).textures.empty() && doc.rows.at(0).properties.empty() &&
          read_mdf2_materials(data, 13, legacy).at(0).master == row.master,
          "Propertyless inspection disagrees with standalone read");
    reject(data, 13, "Stone", "Scale", 0);

    const auto invalid = [](Bytes bytes) {
        reject_layout(bytes);
        try { (void)read_legacy_materials(bytes, StaticProfile::Re3Legacy); }
        catch (const std::runtime_error&) { return; }
        catch (const std::invalid_argument&) { return; }
        throw std::logic_error("Invalid propertyless row accepted");
    };
    for (U32 n = 0; n < end; ++n)
    {
        auto truncated = data;
        // Keep the zero-length value block at EOF to exercise string bounds.
        words(truncated, 64, {n});
        invalid(Bytes(truncated).first(n));
    }
    // Both directory cursors, both strings and the value endpoint are exact.
    // Moving the master into its own suffix can still yield a valid MMTR key.
    for (auto offset : {16u,48u,56u,64u,72u})
        for (unsigned bit = 0; bit < 64; ++bit)
        {
            auto bad = data;
            bad[offset + bit / 8] ^= static_cast<std::byte>(1u << (bit % 8));
            invalid(bad);
        }
}

void edits(const File& original)
{
    const auto test = [&](U32 row, std::string_view property, U32 offset, U32 count) {
        const auto name = row ? "Stone" : "Steel";
        for (U32 i = 0; i < count; ++i)
        {
            const auto bits = offset == 4 ? 0x80000000u : 0xc1234567u;
            auto input = original;
            auto output = write_re3_mdf2_parameter(input, 13, name, property, i, std::bit_cast<float>(bits));
            check(input == original, "Edit modified input");
            std::ranges::fill(input, std::byte{});
            auto expected = original;
            words(expected, values + offset + i * 4, {bits});
            check(output == expected, "Edit escaped the specified component");
            const auto parsed = read_legacy_materials(output, StaticProfile::Re3Legacy);
            const auto component = parsed.at(row).parameters.at(std::string(property)).at(i);
            check(std::bit_cast<U32>(component) == bits, "Component bit mismatch after reopen");
            check(write_re3_mdf2_parameter(output, 13, name, property, i, component) == expected,
                  "No-op lost original bytes");
        }
        reject(original, 13, name, property, count);
    };
    test(0, "Alpha", 4, 1);
    test(0, "ZTint", 16, 3);
    test(1, "Alpha", 40, 2);
    test(1, "ZTint", 48, 4);
}

void malformed(const File& original)
{
    for (auto suffix : {0u,10u,21u,51u}) reject(original, suffix);
    for (auto index : {0x40000000u,0xffffffffu}) reject(original, 13, "Steel", "ZTint", index);
    using F = std::numeric_limits<float>;
    for (float value : {F::infinity(), -F::infinity(), F::quiet_NaN()})
        reject(original, 13, "Steel", "ZTint", 1, value);
    reject(original, 13, "steel");
    reject(original, 13, "Steel", "ztint");
    reject(original, 13, "Steel", "Missing");
    for (std::size_t n = 0; n < original.size(); ++n) reject(Bytes(original).first(n));

    const auto bad = [&](U32 at, U32 word) {
        auto data = original;
        words(data, at, {word});
        reject(data);
    };
    bad(8, 1);            // Options
    bad(80, 304);         // Duplicate material
    bad(232, 420);        // Duplicate property
    bad(172, 1);          // High word of texture extension
    bad(228, 0x10003);    // Nonzero component extension
    bad(64, values - 2);  // Misaligned first value block
    bad(128, values + 28); // Cross-material value overlap
    bad(224, 2);          // Misaligned relative offset
    bad(224, 0xfffffffc);
    bad(224, 24);         // Three floats exceed this block
    bad(248, 20);         // Aliases selected component
    bad(296, 12);         // Partial overlap in unrelated material
    bad(values + 60, 0x7fc00000);
    auto alias = original;
    words(alias, 296, {16,4}); // Identical ranges under different names
    reject(alias);
}

// Flip every bit in the other material's block. Only bit 30 of a live
// 1.0f produces infinity. Gaps are opaque even when they encode NaNs.
void mutations(const File& original)
{
    for (U32 at = values + 32; at < original.size(); at += 4)
        for (U32 bit = 0; bit < 32; ++bit)
        {
            const bool live = at >= values + 40;
            auto input = original;
            words(input, at, {(live ? one : 0xffffffffu) ^ (1u << bit)});
            if (live && bit == 30) { reject(input); continue; }
            auto expected = input;
            words(expected, values + 20, {0x40000000});
            check(write_re3_mdf2_parameter(input, 13, "Steel", "ZTint", 1, 2.0f) == expected,
                  "Mutation escaped its owning value block");
        }
}
} // namespace

int main()
{
    propertyless();
    const auto original = fixture();
    inspection(original);
    edits(original);
    malformed(original);
    mutations(original);
    std::cout << "MDF2.13 parameter checks passed\n";
}
