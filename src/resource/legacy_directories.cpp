#include "reclone/resource/legacy_directories.hpp"
#include "reclone/core/binary_reader.hpp"
#include "../core/utf16.hpp"

#include <bit>
#include <cmath>
#include <set>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
using core::BinaryReader;
void check(bool valid)
{
    if (!valid) throw std::runtime_error("Unsupported or invalid legacy asset directory.");
}

BinaryReader table(AssetBytes file, std::uint64_t at, std::uint64_t size)
{
    check(at <= file.size() && size <= file.size() - at);
    return BinaryReader(file.subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(size)));
}

std::string narrow(BinaryReader& reader)
{
    std::string result;
    for (unsigned i = 0; i < 1024; ++i)
    {
        const auto c = reader.read_u8();
        if (!c) return result;
        result.push_back(static_cast<char>(c));
    }
    throw std::runtime_error("Unterminated asset name.");
}

// The sampled motion paths and joint names are ASCII stored as UTF-16LE.
std::string wide_name(AssetBytes file, std::uint64_t offset)
{
    check(offset && offset < file.size() && offset % 2 == 0);
    BinaryReader data(file.subspan(static_cast<std::size_t>(offset)));
    std::string name;
    for (unsigned i = 0; i < 1024; ++i)
    {
        const auto c = data.read_u16();
        if (!c && !name.empty()) return name;
        check(c >= 32 && c <= 126);
        name.push_back(static_cast<char>(c));
    }
    throw std::runtime_error("Unterminated motion name.");
}

// MOTBANK.3 can store dependency strings before or after its fixed rows.
// Bound the complete string, including the terminator, to one of these regions.
std::string bank_path(AssetBytes file, std::uint64_t offset, std::uint64_t start, std::uint64_t end)
{
    check(offset >= 44 && offset % 2 == 0 && offset < file.size());
    check(offset < start || offset >= end);
    const auto limit = offset < start ? start : file.size();
    auto data = table(file, offset, limit - offset);
    unsigned units = 0;
    auto path = core::detail::read_utf16_z([&]() {
        check(++units <= 1024);
        const auto unit = data.read_u16();
        check(!unit || (unit >= 32 && (unit < 127 || unit >= 160)));
        return unit;
    }, [](const char* reason) { throw std::runtime_error(reason); });
    check(!path.empty());
    return path;
}

MotionInfo read_motion(AssetBytes file, bool standalone, std::size_t& clip_budget)
{
    auto header = table(file, 0, 116);
    check(header.read_u32() == 78 && header.read_string(4) == "mot ");
    header.skip(4);
    check(header.read_u32() <= file.size());
    const auto skeleton = header.read_u64();
    const auto clips = header.read_u64();
    header.seek(80);
    MotionInfo info{};
    info.name = wide_name(file, header.read_u64());
    info.frames = header.read_f32();
    header.seek(104);
    info.bones = header.read_u16();
    info.clips = header.read_u16();
    header.skip(2);
    info.frame_rate = header.read_u16();
    check(std::isfinite(info.frames) && info.frames >= 0 && info.frame_rate && info.bones &&
          info.bones <= 4096 && info.clips && info.clips <= clip_budget && clips >= 116);
    clip_budget -= info.clips;
    std::vector<std::uint32_t> hashes;
    // Embedded motions may share another motion's skeleton. Do not assign the
    // standalone bone table or infer an identity from matching bone counts.
    if (standalone)
    {
        check(skeleton >= 116);
        auto root = table(file, skeleton, 16);
        const auto start = root.read_u64();
        check(start == skeleton + 16 && root.read_u64() == info.bones);
        auto bones = table(file, start, info.bones * 80);
        for (unsigned i = 0; i < info.bones; ++i)
        {
            info.bone_names.push_back(wide_name(file, bones.read_u64()));
            const auto parent = bones.read_u64();
            if (parent)
            {
                check(parent >= start && (parent - start) % 80 == 0 && (parent - start) / 80 < i);
                info.bone_parents.push_back(static_cast<std::int16_t>((parent - start) / 80));
            }
            else info.bone_parents.push_back(-1);
            bones.skip(52);
            hashes.push_back(bones.read_u32());
            bones.skip(8);
        }
    }

    auto rows = table(file, clips, info.clips * 12);
    while (!rows.eof())
    {
        const auto bone = rows.read_u16();
        const auto flags = rows.read_u8();
        rows.skip(1);
        const auto hash = rows.read_u32();
        const auto pointer = rows.read_u32();
        check(bone < info.bones && (!standalone || hashes[bone] == hash) && flags && flags <= 7 && pointer >= 116);
        auto tracks = table(file, pointer, std::popcount(flags) * 20);
        while (!tracks.eof())
        {
            const auto code = tracks.read_u32() >> 20;
            const auto keys = tracks.read_u32();
            const auto frames = tracks.read_u32();
            const auto values = tracks.read_u32();
            const auto unpack = tracks.read_u32();
            check(keys && (code == 2 || code == 4 || code == 5) && values && values < file.size() &&
                  unpack < file.size() && (frames || keys == 1));
            const std::uint64_t width = code == 2 ? 1 : code == 4 ? 2 : 4;
            if (frames) (void)table(file, frames, width * keys);
            ++info.tracks;
        }
    }
    return info;
}
} // namespace

EffectDirectory read_effect_directory(AssetBytes file, std::uint32_t version)
{
    check(version == 1769669 || version == 2228526);
    BinaryReader header(file);
    check(header.read_string(4) == "efxr" && header.read_u32() <= 1);
    const auto count = header.read_u32();
    const auto length = header.read_u32();
    const auto actions = header.read_u32();
    const auto fields = header.read_u32();
    // Only the RE2 type-110 texture field without preceding action records
    // has been checked. Expression parameters and groups remain unsupported.
    check(!fields || (version == 1769669 && fields == 1 && !actions));
    for (unsigned i = 0; i < 3; ++i) check(!header.read_u32());
    EffectDirectory result{};
    std::uint32_t relations = 0;
    if (version == 2228526)
    {
        result.bone_count = header.read_u32();
        relations = header.read_u32();
        check(!header.read_u32());
    }
    check(count && count <= 65535 && actions <= 65535 && result.bone_count <= 4096 && length <= 8u << 20);
    BinaryReader names(header.read_bytes(length));
    for (unsigned i = 0; i < result.bone_count; ++i)
    {
        (void)narrow(names);
        while (names.read_u16()) {}
    }
    auto read = [&](std::vector<std::string>& out, unsigned n) {
        for (unsigned i = 0; i < n; ++i)
        {
            out.push_back(narrow(names));
            check(!out.back().empty());
        }
    };
    read(result.actions, actions);
    read(result.field_names, fields);
    read(result.entries, count);
    check(names.eof());
    (void)table(file, header.position(), result.bone_count * 8ull + relations * 2ull + actions * 12ull + count * 16ull);
    header.skip(result.bone_count * 8 + static_cast<std::size_t>(relations) * 2);
    result.payload_offset = header.position();
    if (fields)
    {
        // REE-Lib EFXFieldParameterValue stores the UTF-16 unit count at
        // byte 44, including the terminator. The string can be unaligned.
        header.skip(12);
        check(header.read_u32() == 110);
        header.skip(28);
        const auto units = header.read_u32();
        check(units >= 2 && units <= 1024);
        std::string path;
        for (std::uint32_t i = 1; i < units; ++i)
        {
            const auto c = header.read_u16();
            check(c >= 32 && c <= 126);
            path.push_back(static_cast<char>(c));
        }
        check(header.read_u16() == 0 && header.remaining() >= count * 16ull);
        result.field_textures.push_back(std::move(path));
    }
    return result;
}

MasterMaterialDirectory read_master_material_directory(AssetBytes file)
{
    BinaryReader header(file);
    check(header.read_string(4) == std::string("SDF\0", 4));
    const auto targets = header.read_u16();
    const auto count = header.read_u16();
    const auto data = header.read_u64();
    const auto end = 16ull + 264ull * targets * count;
    check(targets == 4 && count && count <= 4096 && end < data && data < file.size());
    MasterMaterialDirectory result{targets, {}, static_cast<std::size_t>(data)};
    std::vector<std::uint64_t> offsets;
    for (unsigned t = 0; t < targets; ++t)
        for (unsigned i = 0; i < count; ++i)
        {
            const auto at = header.read_u64();
            header.skip(256);
            if (t == 0)
            {
                check(at >= end && at < data);
                auto text = table(file, at, data - at);
                result.programs.push_back(narrow(text));
                check(!result.programs.back().empty());
                offsets.push_back(at);
            }
            else check(at == offsets[i]);
        }
    return result;
}

JointDirectory read_re2_joint_directory(AssetBytes file)
{
    // JCNS.11, one type-15 multi-remap expression. Other expression families
    // have different layouts, even when the file version is the same.
    BinaryReader header(file);
    check(header.read_u32() == 11 && header.read_string(4) == "jcns");
    header.skip(8);
    check(header.read_u64() == 48 && header.read_u64() == 0 && header.read_u64() == 64 &&
          header.read_u64() == 1 && header.read_u64() == 15 && header.read_u64() == 0 &&
          header.read_u64() == 80 && header.read_u64() == 0);
    const auto inputs = header.read_u64();
    const auto outputs = header.read_u64();
    header.skip(32);
    JointDirectory result{};
    result.inputs = header.read_u16();
    result.outputs = header.read_u16();
    check(header.read_u64() == 0 && result.inputs && result.inputs <= 256 &&
          result.outputs && result.outputs <= 4096 && inputs >= 144 && outputs >= 144);
    auto cones = table(file, inputs, result.inputs * 64);
    check(inputs + result.inputs * 64 <= outputs);
    auto rows = table(file, outputs, result.outputs * 56);
    std::set<std::string> names;
    const auto add_joint = [&](std::uint64_t at) {
        check(at >= 144);
        names.insert(wide_name(file, at));
    };
    while (!cones.eof())
    {
        cones.skip(8);
        add_joint(cones.read_u64());
        cones.skip(48);
    }
    while (!rows.eof())
    {
        const auto cone_drivers = rows.read_u64();
        const auto joint_drivers = rows.read_u64();
        add_joint(rows.read_u64());
        rows.skip(8);
        const auto a = rows.read_u8();
        const auto b = rows.read_u8();
        rows.skip(22);
        result.cone_drivers += a;
        result.joint_drivers += b;
        check(result.cone_drivers + result.joint_drivers <= 65536);
        const auto end = outputs + result.outputs * 56;
        check((!a || cone_drivers >= end) && (!b || joint_drivers >= end));
        auto ranges = table(file, cone_drivers, a * 12);
        while (!ranges.eof())
        {
            check(std::isfinite(ranges.read_f32()) && std::isfinite(ranges.read_f32()));
            ranges.skip(1);
            check(ranges.read_u8() < result.inputs);
            ranges.skip(2);
        }
        auto joints = table(file, joint_drivers, b * 64);
        while (!joints.eof())
        {
            add_joint(joints.read_u64());
            joints.skip(56);
        }
    }
    result.joints.assign(names.begin(), names.end());
    return result;
}

MotionDirectory read_re3_motion_directory(AssetBytes file)
{
    MotionDirectory result;
    BinaryReader header(file);
    const auto version = header.read_u32();
    const auto magic = header.read_string(4);
    std::size_t clip_budget = 1000000;
    if (version == 78 && magic == "mot ")
    {
        result.motions.push_back(read_motion(file, true, clip_budget));
        return result;
    }
    header.skip(8);
    const auto start = header.read_u64();
    if (version == 3 && magic == "mbnk")
    {
        const auto uvar = header.read_u64();
        const auto jmap = header.read_u64();
        const auto count = header.read_u32();
        check(start >= 44 && count && count <= 4096);
        const auto bytes = count * 24;
        auto rows = table(file, start, bytes);
        const auto path = [&](std::uint64_t offset) {
            return bank_path(file, offset, start, start + bytes);
        };
        if (uvar) result.uvar_path = path(uvar);
        if (jmap) result.jmap_path = path(jmap);
        while (!rows.eof())
        {
            result.list_paths.push_back(path(rows.read_u64()));
            result.bank_fields.push_back({rows.read_i32(), rows.read_u32(), rows.read_u64()});
        }
        return result;
    }
    check(version == 99 && magic == "mlst" && start >= 52);
    const auto indices = header.read_u64();
    header.seek(48);
    const auto count = header.read_u32();
    check(count && count <= 65535);
    auto pointers = table(file, start, count * 8);
    check(indices >= start + count * 8);
    (void)table(file, indices, count * 24);
    while (!pointers.eof())
    {
        const auto at = pointers.read_u64();
        if (!at) { ++result.empty_slots; continue; }
        check(at >= start + count * 8 && at < indices);
        auto item = table(file, at, 8);
        if (item.read_u32() == 5 && item.read_string(4) == "mtre")
        {
            ++result.tree_slots;
            continue;
        }
        result.motions.push_back(read_motion(file.subspan(static_cast<std::size_t>(at),
            static_cast<std::size_t>(indices - at)), false, clip_budget));
        result.motions.back().source_offset = static_cast<std::size_t>(at);
    }
    return result;
}
} // namespace reclone::resource
