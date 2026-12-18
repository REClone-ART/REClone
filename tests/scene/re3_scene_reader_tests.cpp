#include "reclone/core/binary_writer.hpp"
#include "reclone/scene/re3_scene_reader.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace
{
using Bytes = std::vector<std::uint8_t>;
using reclone::core::BinaryWriter;
using reclone::scene::Re3SceneReader;
constexpr std::size_t base = 166;

void check(bool valid, const char* message)
{
    if (!valid)
    {
        throw std::runtime_error(message);
    }
}

Bytes fixture()
{
    Bytes data(base + 152, 0x9b);
    BinaryWriter out(std::as_writable_bytes(std::span(data)));
    out.write_u32(0x004e4353);
    for (int i = 0; i < 5; ++i) { out.write_u32(1); }
    for (auto offset : {96, 112, 128, 144, 166}) { out.write_u64(offset); }
    out.skip(16);
    out.write_i32(0);
    out.write_i32(3);
    out.write_i16(2);
    out.write_u16(0xcafe);
    out.write_i32(0);
    out.write_i32(3);
    out.write_i32(-1);
    out.seek(112);
    out.write_u64(160);
    out.seek(128);
    out.write_u32(160);
    out.write_i32(3);
    out.seek(144);
    out.write_u32(42);
    out.write_u32(100);
    out.write_u64(164);
    out.write_utf16(std::u16string_view(u"X\0\0", 3));
    check(out.position() == base, "Shifted RSZ base");
    for (auto v : {0x005a5352, 16, 5, 7, 1, 0}) { out.write_u32(v); }
    for (auto offset : {72, 148, 128}) { out.write_u64(offset); }
    for (auto index : {3, 1, 2, 4, 5}) { out.write_u32(index); }
    out.skip(4);
    for (unsigned i = 0; i < 7; ++i)
    {
        out.write_u32(i);
        out.write_u32(2 * i);
    }
    out.write_u32(6);
    out.write_u32(99);
    out.write_u64(144);
    out.write_utf16(std::u16string_view(u"Y\0", 2));
    out.write_u32(0x11223344);
    check(out.eof(), "Fixture extent");
    return data;
}

void valid_scene()
{
    auto input = fixture();
    const auto original = input;
    const auto result = Re3SceneReader{}.read(input);
    check(result.succeeded() && !result.error && input == original, "Read-only scene");
    const auto& doc = *result.document;
    input.clear();
    auto recovered = doc.prefix;
    recovered.insert(recovered.end(), doc.rsz.raw_data.begin(), doc.rsz.raw_data.end());
    check(recovered == original && doc.rsz_offset() == base, "Retain gaps and opaque bytes");
    check(doc.objects.size() == 1 && doc.objects[0].guid[0] == 0x9b &&
          doc.objects[0].unknown == 0xcafe && doc.objects[0].parent == 3 &&
          doc.component_count == 2 && doc.folders[0].id == 3 && doc.unclaimed_slots == 1 &&
          doc.rsz.object_table[0] == 3 && doc.rsz.object_table[1] == 1, "Slot identities");
    check(doc.resources[0].utf8 == "X" && doc.prefabs[0].path.file_offset == 160 &&
          doc.prefabs[0].parent == 3 && doc.userdata[0].path.file_offset == 164 &&
          doc.userdata[0].path.utf8.empty() && doc.userdata[0].crc == 100 &&
          doc.external[0].instance == 6 && doc.external[0].path.utf8 == "Y" &&
          doc.external[0].path.file_offset == base + 144, "Path origins and aliases");
}

void malformed()
{
    const auto input = fixture();
    const auto reject = [&](std::size_t offset, std::uint32_t value, const char* code) {
        auto changed = input;
        BinaryWriter out(std::as_writable_bytes(std::span(changed)));
        out.seek(offset);
        out.write_u32(value);
        const auto result = Re3SceneReader{}.read(changed);
        check(!result.document && result.error && result.error->code == code &&
              !result.error->message.empty(), code);
    };
    reject(0, 0, "header");
    reject(4, 65537, "limit");
    reject(24, 95, "extent");
    reject(32, 0, "extent");
    reject(48, 155, "extent");
    reject(60, 0xffffffffu, "extent");
    reject(80, 3, "object-id");
    reject(84, 0, "cycle");
    reject(84, 1, "parent-id");
    reject(84, 4, "parent-id");
    reject(88, 3, "components");
    reject(88, 9, "components");
    reject(88, 0xffff, "components");
    reject(92, 1, "prefab-id");
    reject(100, 0, "parent-id");
    reject(100, 3, "cycle");
    reject(112, 159, "path-range");
    reject(116, 1, "path-range");
    reject(128, base, "path-range");
    reject(152, 165, "unterminated");
    reject(160, 0xd800, "utf16");
    reject(base, 0, "rsz");
    reject(base + 4, 8, "rsz");
    reject(base + 48, 7, "rsz");
    reject(base + 48, 0, "rsz");
    reject(base + 72, 1, "rsz");
    reject(base + 128, 7, "rsz");
    reject(base + 136, 143, "rsz");
    for (std::size_t end = 0; end < base + 148; ++end)
    {
        const auto result = Re3SceneReader{}.read(std::span(input).first(end));
        check(!result.succeeded() && result.error, "Truncated structure");
    }
    check(Re3SceneReader{}.read(std::span(input).first(base + 148)).succeeded(),
          "Opaque payload can be empty");
}

void deep_folders()
{
    constexpr unsigned count = 20000;
    constexpr unsigned start = 64 + count * 8;
    constexpr unsigned instances = 48 + count * 4;
    Bytes data(start + instances + 16);
    BinaryWriter out(std::as_writable_bytes(std::span(data)));
    out.write_u32(0x004e4353);
    out.seek(12);
    out.write_u32(count);
    out.seek(24);
    out.write_u64(64);
    out.seek(56);
    out.write_u64(start);
    for (unsigned i = 0; i < count; ++i)
    {
        out.write_u32(i);
        out.write_u32(i + 1 == count ? 0xffffffffu : i + 1);
    }
    out.write_u32(0x005a5352);
    out.write_u32(16);
    out.write_u32(count);
    out.write_u32(2);
    out.skip(8);
    out.write_u64(instances);
    out.write_u64(instances + 16);
    out.skip(8);
    for (unsigned i = 0; i < count; ++i) { out.write_u32(1); }
    out.skip(8);
    out.write_u32(1);
    check(Re3SceneReader{}.read(data).succeeded(), "Deep forward chain with shared instances");
    out.seek(start - 4);
    out.write_u32(0);
    check(!Re3SceneReader{}.read(data).succeeded(), "Deep parent cycle");
}
} // namespace

int main()
{
    try
    {
        valid_scene();
        malformed();
        deep_folders();
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
