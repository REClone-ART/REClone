#include "reclone/resource/cfil.hpp"
#include "reclone/core/binary_writer.hpp"

#include <algorithm>
#include <stdexcept>

namespace reclone::resource
{
namespace
{
constexpr unsigned magic = 0x4c494643;
constexpr std::size_t max_guids = 65536;

void check(bool valid)
{
    if (!valid) throw std::runtime_error("Invalid, ambiguous or unsupported CFIL layout.");
}

template<class T>
void take(core::BinaryReader& reader, T& out)
{
    std::ranges::copy(reader.read_bytes(out.size()), out.begin());
}

std::size_t padding(std::size_t count)
{
    return (4 - (count % 4)) % 4;
}
} // namespace

Cfil read_cfil(std::span<const std::byte> bytes, unsigned version)
{
    core::BinaryReader r(bytes);
    check(r.read_u32() == magic);
    if (version == 3)
    {
        CfilIndices out;
        out.layer = r.read_u8();
        const auto count = r.read_u8();
        take(r, out.reserved);
        if (!count) check(r.read_i32() == -1);
        for (unsigned i = 0; i < count; ++i) out.masks.push_back(r.read_u8());
        out.alignment.resize(padding(count));
        take(r, out.alignment);
        take(r, out.trailer);
        check(r.eof());
        return out;
    }
    check(version == 7);
    const auto masks = r.read_u32();
    const auto attrs = r.read_u32();
    check(masks <= max_guids && attrs <= max_guids - masks);
    CfilGuids out;
    out.status_raw = r.read_u32();
    take(r, out.layer);
    take(r, out.material_raw);
    // REE-Lib reads a terminal offset here. REasy reads a second table.
    // Contiguous tables agree for zero attributes. Reject gaps and aliases.
    check(r.read_u64() == 64 && r.read_u64() == 64 + 16ull*masks);
    check(r.remaining() == 16ull*(masks + attrs));
    out.masks.resize(masks);
    out.attributes.resize(attrs);
    for (auto& mask : out.masks) take(r, mask);
    for (auto& attr : out.attributes) take(r, attr);
    return out;
}

std::vector<std::byte> write_cfil(const Cfil& document)
{
    if (const auto* d = std::get_if<CfilIndices>(&document))
    {
        const auto count = d->masks.size();
        check(count <= 255);
        const auto pad = padding(count);
        check(d->alignment.empty() || d->alignment.size() == pad);
        std::vector<std::byte> bytes(24 + (count ? count + pad : 4));
        core::BinaryWriter w(bytes);
        w.write_u32(magic);
        w.write_u8(d->layer);
        w.write_u8(static_cast<std::uint8_t>(count));
        w.write_bytes(d->reserved);
        if (!count) w.write_i32(-1);
        for (const auto id : d->masks) w.write_u8(id);
        if (d->alignment.empty()) w.skip(pad);
        else w.write_bytes(d->alignment);
        w.write_bytes(d->trailer);
        return bytes;
    }
    const auto& d = std::get<CfilGuids>(document);
    check(d.masks.size() <= max_guids && d.attributes.size() <= max_guids - d.masks.size());
    std::vector<std::byte> bytes(64 + 16*(d.masks.size() + d.attributes.size()));
    core::BinaryWriter w(bytes);
    w.write_u32(magic);
    w.write_u32(static_cast<std::uint32_t>(d.masks.size()));
    w.write_u32(static_cast<std::uint32_t>(d.attributes.size()));
    w.write_u32(d.status_raw);
    w.write_bytes(d.layer);
    w.write_bytes(d.material_raw);
    w.write_u64(64);
    w.write_u64(64 + 16*d.masks.size());
    for (const auto& mask : d.masks) w.write_bytes(mask);
    for (const auto& attr : d.attributes) w.write_bytes(attr);
    return bytes;
}
} // namespace reclone::resource
