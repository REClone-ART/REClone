#include "reclone/scene/re3_scene_reader.hpp"
#include "reclone/core/binary_reader.hpp"

#include <algorithm>
#include <utility>

namespace reclone::scene
{
namespace
{
using Bytes = std::span<const std::uint8_t>;
using core::BinaryReader;
using Reader = Re3SceneReader;

[[noreturn]] void fail(const char* code, const char* section, std::size_t offset,
                       std::string message)
{
    throw SceneError{code, section, offset, std::move(message)};
}

void append_utf8(std::string& value, std::uint32_t cp)
{
    if (cp < 0x80)
    {
        value.push_back(static_cast<char>(cp));
        return;
    }
    const unsigned tail = cp < 0x800 ? 1 : cp < 0x10000 ? 2 : 3;
    const unsigned lead = tail == 1 ? 0xc0 : tail == 2 ? 0xe0 : 0xf0;
    value.push_back(static_cast<char>(lead | (cp >> (6 * tail))));
    for (auto i = tail; i > 0; --i)
    {
        value.push_back(static_cast<char>(0x80 | ((cp >> (6 * (i - 1))) & 0x3f)));
    }
}

// Read only within the indicated string pool. Charge aliased paths again
// to bound the expanded report, even if thousands of rows share a string.
class Paths
{
public:
    explicit Paths(Bytes input) : bytes_(input) {}

    ScenePath read(std::uint64_t pointer, std::size_t field, std::size_t origin,
                   std::size_t first, std::size_t end)
    {
        if (!pointer)
        {
            return {};
        }
        if (pointer >= end - origin || origin + pointer < first)
        {
            fail("path-range", "strings", field, "Pointer outside its string pool.");
        }
        const auto start = origin + static_cast<std::size_t>(pointer);
        BinaryReader text(std::as_bytes(bytes_.subspan(start, end - start)));
        ScenePath result{start, {}};
        const auto unit = [&]() {
            if (text.remaining() < 2)
            {
                fail("unterminated", "strings", start, "Missing UTF-16 terminator.");
            }
            if (text.position() / 2 >= Reader::max_path_units || !remaining_)
            {
                fail("limit", "strings", start, "Scene path budget exceeded.");
            }
            --remaining_;
            return text.read_u16();
        };
        while (const auto high = unit())
        {
            if (high >= 0xd800 && high <= 0xdbff)
            {
                const auto low = unit();
                if (low < 0xdc00 || low > 0xdfff)
                {
                    fail("utf16", "strings", start, "Invalid UTF-16 surrogate pair.");
                }
                append_utf8(result.utf8, 0x10000u + (high - 0xd800u) * 1024 + (low - 0xdc00u));
            }
            else if (high >= 0xdc00 && high <= 0xdfff)
            {
                fail("utf16", "strings", start, "Unexpected low surrogate.");
            }
            else
            {
                append_utf8(result.utf8, high);
            }
        }
        return result;
    }

private:
    Bytes bytes_;
    std::size_t remaining_ = Reader::max_total_path_units;
};

enum class Role { Unclaimed, Object, Component, Folder };
struct Slot
{
    Role role = Role::Unclaimed;
    std::int32_t parent = -1;
    std::size_t parent_field = 0;
    enum class Visit { New, Active, Done } visit = Visit::New;
};

void validate_slots(Re3Scene& scene)
{
    const auto count = scene.rsz.object_table.size();
    std::vector<Slot> slots(count);
    const auto claim = [&](std::int32_t id, Role role, std::int32_t parent, std::size_t pos) {
        if (id < 0 || static_cast<std::size_t>(id) >= count ||
            slots[id].role != Role::Unclaimed)
        {
            fail("object-id", "objects", pos, "Invalid or duplicate object-table slot.");
        }
        slots[id] = {role, parent, pos + 4};
    };
    for (std::size_t i = 0; i < scene.folders.size(); ++i)
    {
        const auto& folder = scene.folders[i];
        claim(folder.id, Role::Folder, folder.parent, scene.folder_offset + i * 8);
    }
    for (std::size_t i = 0; i < scene.objects.size(); ++i)
    {
        const auto& object = scene.objects[i];
        const auto field = Reader::header_size + 32 * i + 16;
        claim(object.id, Role::Object, object.parent, field);
        if (object.prefab < -1 || (object.prefab >= 0 &&
            static_cast<std::size_t>(object.prefab) >= scene.prefabs.size()))
        {
            fail("prefab-id", "objects", field + 12, "Invalid prefab index.");
        }
        if (object.component_count > count - static_cast<std::size_t>(object.id) - 1)
        {
            fail("components", "objects", field + 8, "Component run exceeds object table.");
        }
        for (std::size_t j = 1; j <= object.component_count; ++j)
        {
            auto& target = slots[object.id + j];
            if (target.role != Role::Unclaimed)
            {
                fail("components", "objects", field + 8, "Overlapping component run.");
            }
            target.role = Role::Component;
        }
        scene.component_count += object.component_count;
    }

    // Validate the completed index. Forward references are possible. Use
    // iterative coloring so a deep parent chain cannot exhaust the stack.
    std::vector<Slot*> path;
    for (auto& start : slots)
    {
        if (start.role == Role::Unclaimed)
        {
            ++scene.unclaimed_slots;
            continue;
        }
        auto* slot = &start;
        while (slot->visit != Slot::Visit::Done && slot->parent != -1)
        {
            if (slot->visit == Slot::Visit::Active)
            {
                fail("cycle", "parents", slot->parent_field, "Cycle in parent links.");
            }
            slot->visit = Slot::Visit::Active;
            path.push_back(slot);
            const auto id = slot->parent;
            if (id < 0 || static_cast<std::size_t>(id) >= count ||
                (slots[id].role != Role::Folder &&
                 !(slot->role == Role::Object && slots[id].role == Role::Object)))
            {
                fail("parent-id", "parents", slot->parent_field, "Invalid parent target.");
            }
            slot = &slots[id];
        }
        for (auto* visited : path)
        {
            visited->visit = Slot::Visit::Done;
        }
        path.clear();
    }
}

Re3Scene parse(Bytes bytes)
{
    if (bytes.size() > Reader::max_file_bytes)
    {
        fail("limit", "header", 0, "SCN exceeds the file budget.");
    }
    BinaryReader reader(std::as_bytes(bytes));
    if (bytes.size() < Reader::header_size || reader.read_u32() != 0x004e4353)
    {
        fail("header", "header", 0, "Expected a complete SCN.20 header and SCN signature.");
    }
    const auto count = [&]() {
        const auto n = reader.read_u32();
        if (n > rsz::re3_table_limit)
        {
            fail("limit", "header", reader.position() - 4, "Invalid or excessive table count.");
        }
        return n;
    };
    const auto objects = count();
    const auto resources = count();
    const auto folders = count();
    const auto prefabs = count();
    const auto userdata = count();
    reader.seek(56);
    const auto raw_base = reader.read_u64();
    const auto object_end = Reader::header_size + 32ull * objects;
    if (raw_base < object_end || raw_base > bytes.size() || bytes.size() - raw_base < 48)
    {
        fail("extent", "header", 56, "Invalid RSZ base or truncated scene.");
    }
    const auto base = static_cast<std::size_t>(raw_base);
    std::size_t pool = static_cast<std::size_t>(object_end);
    reader.seek(24);
    const auto section = [&](const char* name, std::uint32_t entries, std::size_t stride) {
        const auto offset = reader.read_u64();
        if (!entries && !offset)
        {
            return std::size_t{0};
        }
        if (offset < pool || offset > base || entries > (base - offset) / stride)
        {
            fail("extent", name, reader.position() - 8, "Invalid table order or extent.");
        }
        pool = static_cast<std::size_t>(offset) + stride * entries;
        return static_cast<std::size_t>(offset);
    };
    Re3Scene scene;
    scene.folder_offset = section("folders", folders, 8);
    scene.resource_offset = section("resources", resources, 8);
    scene.prefab_offset = section("prefabs", prefabs, 8);
    scene.userdata_offset = section("userdata", userdata, 16);

    auto inner = rsz::read_re3_v16(bytes.subspan(base));
    if (!inner.succeeded())
    {
        fail("rsz", "rsz", base, std::move(inner.error_message));
    }
    scene.rsz = std::move(*inner.document);
    reader.seek(Reader::header_size);
    for (std::size_t i = 0; i < objects; ++i)
    {
        GameObject object{};
        for (auto& byte : object.guid)
        {
            byte = reader.read_u8();
        }
        object.id = reader.read_i32();
        object.parent = reader.read_i32();
        const auto n = reader.read_i16();
        if (n < 0)
        {
            fail("components", "objects", reader.position() - 2, "Negative component count.");
        }
        object.component_count = static_cast<std::uint16_t>(n);
        object.unknown = reader.read_u16();
        object.prefab = reader.read_i32();
        scene.objects.push_back(object);
    }
    reader.seek(scene.folder_offset);
    for (std::size_t i = 0; i < folders; ++i)
    {
        scene.folders.push_back({reader.read_i32(), reader.read_i32()});
    }

    Paths paths(bytes);
    reader.seek(scene.resource_offset);
    for (std::size_t i = 0; i < resources; ++i)
    {
        const auto field = reader.position();
        scene.resources.push_back(paths.read(reader.read_u64(), field, 0, pool, base));
    }
    reader.seek(scene.prefab_offset);
    for (std::size_t i = 0; i < prefabs; ++i)
    {
        const auto field = reader.position();
        scene.prefabs.push_back({paths.read(reader.read_u32(), field, 0, pool, base),
                                 reader.read_i32()});
    }
    reader.seek(scene.userdata_offset);
    for (std::size_t i = 0; i < userdata; ++i)
    {
        const auto field = reader.position() + 8;
        scene.userdata.push_back({reader.read_u32(), reader.read_u32(),
                                  paths.read(reader.read_u64(), field, 0, pool, base)});
    }
    const auto& header = scene.rsz.header;
    const auto start = base + static_cast<std::size_t>(*header.userdata_info_offset);
    const auto end = base + static_cast<std::size_t>(*header.data_offset);
    reader.seek(start);
    for (std::size_t i = 0; i < *header.userdata_count; ++i)
    {
        const auto field = reader.position() + 8;
        const auto path_start = start + 16ull * *header.userdata_count;
        scene.external.push_back({reader.read_u32(), reader.read_u32(),
                                  paths.read(reader.read_u64(), field, base, path_start, end)});
    }
    validate_slots(scene);
    scene.prefix.assign(bytes.begin(), bytes.begin() + base);
    return scene;
}
} // namespace

SceneReadResult Re3SceneReader::read(Bytes bytes) const
{
    try
    {
        return {parse(bytes), {}};
    }
    catch (const SceneError& error)
    {
        return {{}, error};
    }
}
} // namespace reclone::scene
