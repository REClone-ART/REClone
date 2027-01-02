#include "reclone/render/legacy_mdf2_create.hpp"

#include "reclone/core/binary_writer.hpp"
#include "reclone/render/mdf2.hpp"
#include "../resource/name_hash.hpp"

#include <cmath>
#include <map>
#include <stdexcept>
#include <string_view>

namespace reclone::render
{
namespace
{
using core::BinaryWriter;
using resource::detail::hash_ascii;
using resource::detail::hash_ascii_utf16le;

void check(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

// Physical copies occur in table order, even when a descriptor points
// back to the first occurrence of an identical label in another table.
template<class Visit>
void visit_labels(std::span<const LegacyMdfMaterial> materials, Visit visit)
{
    for (const auto& m : materials)
    {
        visit(m.name);
        visit(m.master_path);
    }
    for (const auto& m : materials)
        for (const auto& t : m.textures)
        {
            visit(t.name);
            visit(t.path);
        }
    for (const auto& m : materials)
        for (const auto& p : m.properties) visit(p.name);
}

void descriptor(BinaryWriter& table, std::string_view name, std::size_t offset)
{
    table.write_u64(offset);
    table.write_u32(hash_ascii_utf16le(name, false));
    table.write_u32(hash_ascii(name));
}

std::vector<std::byte> create_legacy(std::span<const LegacyMdfMaterial> materials,
                                     resource::Mdf2Profile profile)
{
    check(!materials.empty() && materials.size() <= 255, "Expected 1 to 255 legacy MDF2 materials.");
    const bool re3 = profile == resource::Mdf2Profile::Re3Legacy;
    const bool propertyless = re3 && materials.size() == 1 && materials.front().properties.empty()
                              && materials.front().textures.empty();

    // Bound every count before multiplying or narrowing. Each property
    // contributes at most 16 bytes, including any final block padding.
    std::size_t texture_count = 0, property_count = 0, value_bytes = 0;
    for (const auto& m : materials)
    {
        check(m.textures.size() <= 256 && m.properties.size() <= 1024,
              "Expected up to 256 textures and 1024 properties per material.");
        check(!m.properties.empty() || propertyless,
              "Only a single textureless RE3 legacy material may omit properties.");
        texture_count += m.textures.size();
        property_count += m.properties.size();
        check(texture_count + property_count <= 8192, "MDF2 descriptor budget exceeded.");
        for (const auto& p : m.properties)
        {
            check(!p.values.empty() && p.values.size() <= 4, "Expected 1 to 4 property components.");
            for (float f : p.values) check(std::isfinite(f), "Expected finite property components.");
            value_bytes += 4 * p.values.size();
        }
        value_bytes += (16 - value_bytes % 16) % 16;
    }
    const auto texture_start = 16 + 64 * materials.size();
    const auto property_start = texture_start + (re3 ? 32 : 24) * texture_count;
    const auto pool_start = property_start + 24 * property_count;
    auto value_start = pool_start;
    visit_labels(materials, [&](std::string_view label) {
        check(!label.empty() && label.size() <= 1023, "Invalid legacy MDF2 label length.");
        for (char c : label) check(c >= 32 && c <= 126, "Expected printable ASCII in legacy MDF2 label.");
        value_start += 2 * (label.size() + 1);
        check(value_start + value_bytes <= (16u << 20), "MDF exceeds inspection budget.");
    });

    std::vector<std::byte> file(value_start + value_bytes);
    const std::span bytes(file);
    BinaryWriter rows(bytes.first(texture_start));
    BinaryWriter textures(bytes.subspan(texture_start, property_start - texture_start));
    BinaryWriter properties(bytes.subspan(property_start, pool_start - property_start));
    BinaryWriter pool(bytes.subspan(pool_start, value_start - pool_start));
    BinaryWriter values(bytes.subspan(value_start));
    std::map<std::string_view, std::size_t> first;
    visit_labels(materials, [&](std::string_view label) {
        first.try_emplace(label, pool_start + pool.position());
        for (char c : label) pool.write_u16(static_cast<std::uint16_t>(c));
        pool.write_u16(0);
    });

    rows.write_u32(0x0046444d);
    rows.write_u16(1);
    rows.write_u16(static_cast<std::uint16_t>(materials.size()));
    rows.write_u64(0);
    for (const auto& m : materials)
    {
        const auto tt = texture_start + textures.position();
        const auto pt = property_start + properties.position();
        const auto start = values.position();
        for (const auto& t : m.textures)
        {
            descriptor(textures, t.name, first.at(t.name));
            textures.write_u64(first.at(t.path));
            if (re3) textures.write_u64(0); // No texture lock or reserved data.
        }
        for (const auto& p : m.properties)
        {
            descriptor(properties, p.name, first.at(p.name));
            const auto relative = static_cast<std::uint32_t>(values.position() - start);
            if (re3)
            {
                properties.write_u32(relative);
                properties.write_u16(static_cast<std::uint16_t>(p.values.size()));
                properties.write_u16(0); // No property lock.
            }
            else
            {
                properties.write_u32(static_cast<std::uint32_t>(p.values.size()));
                properties.write_u32(relative);
            }
            for (float f : p.values) values.write_f32(f);
        }
        // Align relative to the value region. The UTF-16 pool may end at 2 mod 4.
        values.align(16, std::byte{});
        rows.write_u64(first.at(m.name));
        rows.write_u32(hash_ascii_utf16le(m.name, false));
        rows.write_u32(static_cast<std::uint32_t>(values.position() - start));
        rows.write_u32(static_cast<std::uint32_t>(m.properties.size()));
        rows.write_u32(static_cast<std::uint32_t>(m.textures.size()));
        rows.write_u32(m.shader_type);
        rows.write_u32(m.flags);
        rows.write_u64(pt);
        rows.write_u64(tt);
        rows.write_u64(value_start + start);
        // The propertyless form requires two adjacent, separately addressed
        // strings even when the name and master path have identical text.
        rows.write_u64(propertyless ? pool_start + 2 * (m.name.size() + 1) : first.at(m.master_path));
    }
    check(rows.eof() && textures.eof() && properties.eof() && pool.eof() && values.eof(),
          "Legacy MDF2 output extent mismatch.");
    // Reuse the profile's reader for uniqueness, path and dependency checks.
    (void)inspect_mdf2(file, re3 ? 13 : 10, profile);
    return file;
}
} // namespace

std::vector<std::byte> create_mdf10(std::span<const Mdf10Material> materials, resource::Mdf2Profile profile)
{
    using Profile = resource::Mdf2Profile;
    check(profile == Profile::Re2Legacy || profile == Profile::Dmc5Legacy,
          "MDF2.10 creation requires RE2 legacy or DMC5.");
    return create_legacy(materials, profile);
}

std::vector<std::byte> create_mdf13(std::span<const LegacyMdfMaterial> materials, resource::Mdf2Profile profile)
{
    check(profile == resource::Mdf2Profile::Re3Legacy, "MDF2.13 creation requires RE3 legacy.");
    return create_legacy(materials, profile);
}
} // namespace reclone::render
