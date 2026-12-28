#include "reclone/core/binary_writer.hpp"
#include "reclone/resource/sf6_mmtr.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
using namespace reclone::resource;
using reclone::core::BinaryWriter;
using File = std::vector<std::byte>;
constexpr auto old_version = 221102761u;
constexpr auto new_version = 250109895u;
constexpr std::size_t buffer = 808, field = 840, binding = 856, compact = 864, shader = 891;
constexpr std::uint64_t key = 0xfedcba9876543210ull;

void check(bool valid)
{
    if (!valid) throw std::logic_error("SF6 MMTR regression");
}

template<class F> void reject(F attempt)
{
    try { (void)attempt(); }
    catch (const std::runtime_error&) { return; }
    throw std::logic_error("Unexpected SF6 MMTR acceptance");
}

void header(BinaryWriter& w, std::size_t boundary)
{
    w.write_u32(0x00464453);
    w.write_u16(3);
    w.write_u16(1);
    w.write_u64(boundary);
}

File fixture()
{
    // Three target rows share a pixel shader, compact declaration and constant buffer.
    File bytes(shader + 3 + 8);
    BinaryWriter w(bytes);
    header(w, shader);
    for (auto row : {16u, 280u, 544u})
    {
        w.seek(row);
        w.write_u64(868);
        w.seek(row + 48);
        w.write_u64(shader);
        w.seek(row + 96);
        w.write_u64(compact);
        w.write_u64(binding);
        w.write_u64(buffer);
        w.seek(row + 204);
        w.write_u32(3);
        w.seek(row + 212);
        w.write_u32(1);
        w.seek(row + 220);
        w.write_u8(1);
        w.seek(row + 246);
        w.write_u8(1);
        w.seek(row + 248);
        w.write_u32(1);
        w.seek(row + 255);
        w.write_u8(0x9e);
        w.seek(row + 262);
        w.write_u16(41);
    }
    check(w.position() == buffer);
    w.write_u64(872);
    w.write_u32(0xcc71ed34); // MurmurHash3 x86_32, seed 0xffffffff, ASCII "UserMaterial".
    w.write_u32(0);
    w.write_u32(16);
    w.write_u32(1);
    w.write_u64(field);
    w.write_u64(885);
    w.write_u32(0x430bc704); // "Color" has a one-byte hash tail.
    w.write_u16(12);
    w.write_u16(4);
    check(w.position() == binding);
    w.write_u64(0xff1017098007ff01ull);
    w.write_u32(0x75fffeff);
    for (std::string_view text : {"Run", "UserMaterial", "Color"})
    {
        w.write_string(text);
        w.write_u8(0);
    }
    check(w.position() == shader);
    w.write_string("abc");
    w.write_u64(key);
    check(w.eof());
    return bytes;
}

File declarations(std::uint32_t count, std::size_t users, std::string_view name = "P")
{
    // Zero is a valid compact word. Charge the full count for each referring row.
    const auto pool = 808 + 4 * std::size_t{count};
    File bytes(pool + name.size() + 1);
    BinaryWriter w(bytes);
    header(w, bytes.size());
    for (std::size_t i = 0; i < 3; ++i)
    {
        const auto row = 16 + i * 264;
        w.seek(row);
        w.write_u64(pool);
        if (i >= users) continue;
        w.seek(row + 96);
        w.write_u64(808);
        w.seek(row + 248);
        w.write_u32(count);
    }
    w.seek(pool);
    w.write_string(name);
    return bytes;
}

Sf6MasterMaterial inspect(std::span<const std::byte> bytes)
{
    return inspect_sf6_mmtr(bytes, old_version);
}
} // namespace

int main()
{
    const auto data = fixture();
    for (auto version : {old_version, new_version})
    {
        const auto doc = inspect_sf6_mmtr(data, version);
        check(doc.size == 902 && doc.suffix == version && doc.shader_offset == shader);
        for (std::size_t i = 0; i < doc.targets.size(); ++i)
        {
            const auto& row = doc.targets[i].at(0);
            check(row.offset == 16 + 264 * i && row.name == "Run" && row.name_offset == 868);
            check(row.requirements == 0x9e && row.topology == 41 && row.stage_bindings == 1);
            check(row.stage_counts[0][4] == 1 && row.compact_offset == compact && row.compact.at(0) == 0x75fffeff);
            const auto& pixel = row.payloads[5];
            check(pixel.offset == shader && pixel.size == 3 && pixel.cache_key == key);
            const auto& cb = row.declarations.at(0);
            check(cb.kind == Sf6ResourceKind::ConstantBuffer && cb.name == "UserMaterial" && cb.byte_size == 16);
            check(cb.binding_offset == binding && cb.metadata_offset == buffer && cb.variables_offset == field);
            check(cb.stage_mask == 16 && cb.type == 255 && cb.slots[1] == 255 && cb.slots[4] == 9);
            const auto& variable = cb.variables.at(0);
            check(variable.name == "Color" && variable.name_offset == 885 && variable.offset == field);
            check(variable.byte_offset == 12 && variable.raw_size == 4 && variable.byte_size == 4);
        }
    }
    for (auto version : {0u, 220720447u, 2109101635u, 0xffffffffu})
        reject([&] { return inspect_sf6_mmtr(data, version); });

    for (std::size_t n = 0; n < data.size(); ++n)
        reject([&] { return inspect(std::span(data).first(n)); });
    // Single-bit changes to the header, row pointers, counts, dimensions and
    // hashes must fail. Requirements and topology have multiple valid values.
    for (std::size_t i = 0; i < field + 12; ++i)
    {
        if (i >= 16 && i < buffer)
        {
            const auto offset = (i - 16) % 264;
            if (offset == 255 || offset >= 262) continue;
        }
        if (i >= buffer + 16 && i < buffer + 20) continue; // Larger buffers also fit.
        for (unsigned bit = 0; bit < 8; ++bit)
        {
            auto bad = data;
            bad[i] ^= static_cast<std::byte>(1u << bit);
            reject([&] { return inspect(bad); });
        }
    }
    auto bad = data;
    bad[16 + 255] = std::byte{0x9f};
    reject([&] { return inspect(bad); });
    bad = data;
    bad[16 + 262] = std::byte{42};
    reject([&] { return inspect(bad); });
    bad = data;
    bad[544 + 220] = std::byte{0};
    bad[544 + 216] = std::byte{1}; // Same total, wrong lane on the last alias.
    reject([&] { return inspect(bad); });
    bad = data;
    BinaryWriter alias(bad);
    alias.seek(544 + 48);
    alias.write_u64(shader + 1);
    bad[544 + 204] = std::byte{2}; // Two payload bytes and the same key overlap a longer block.
    reject([&] { return inspect(bad); });
    bad = data;
    bad[buffer + 16] = std::byte{15};
    reject([&] { return inspect(bad); });
    for (auto pos : {field + 12, field + 14, binding + 6, binding + 7, compact + 1, shader - 1})
    {
        bad = data;
        bad[pos] ^= std::byte{1};
        reject([&] { return inspect(bad); });
    }
    bad = data;
    bad.push_back(std::byte{});
    reject([&] { return inspect(bad); });

    auto wide = data;
    BinaryWriter w(wide);
    w.seek(field + 12);
    w.write_u32(0);
    reject([&] { return inspect(wide); });
    w.seek(buffer + 16);
    w.write_u32(65536);
    const auto doc = inspect(wide);
    const auto& variable = doc.targets[2].at(0).declarations.at(0).variables.at(0);
    check(variable.raw_size == 0 && variable.byte_size == 65536 && variable.byte_offset == 0);
    wide[field + 12] = std::byte{1};
    reject([&] { return inspect(wide); });

    // Equal program names can live at different addresses across targets.
    auto split = declarations(0, 0);
    split.resize(812);
    BinaryWriter copy(split);
    header(copy, split.size());
    copy.seek(544);
    copy.write_u64(810);
    split[810] = std::byte{'P'};
    check(inspect(split).targets[2].at(0).name_offset == 810);
    split[810] = std::byte{'p'};
    reject([&] { return inspect(split); });

    check(inspect(declarations(32768, 2)).targets[1].at(0).compact.size() == 32768);
    reject([] { return inspect(declarations(32768, 3)); });
    check(inspect(declarations(65536, 1)).targets[0].at(0).compact.size() == 65536);
    reject([] { return inspect(declarations(65537, 1)); });
    check(inspect(declarations(0, 0, std::string(511, 'A'))).targets[0].at(0).name.size() == 511);
    reject([] { return inspect(declarations(0, 0, std::string(512, 'A'))); });
    check(data == fixture());
}
