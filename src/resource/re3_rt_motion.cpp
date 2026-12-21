#include "reclone/resource/re3_rt_motion.hpp"
#include "reclone/core/binary_reader.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
using Bytes = std::span<const std::byte>;
using core::BinaryReader;

void require(bool valid)
{
    if (!valid) throw std::runtime_error("Invalid or unsupported RE3 RT motion directory.");
}

BinaryReader table(Bytes data, std::uint64_t offset, std::size_t size)
{
    require(offset <= data.size() && size <= data.size() - offset);
    return BinaryReader(data.subspan(static_cast<std::size_t>(offset), size));
}

// Restrict names to the observed printable ASCII subset of UTF-16LE.
std::string name_at(Bytes data, std::uint64_t offset, std::uint64_t minimum)
{
    require(offset >= minimum && offset < data.size() && offset % 2 == 0);
    BinaryReader reader(data.subspan(static_cast<std::size_t>(offset)));
    std::string name;
    while (name.size() < 1024)
    {
        const auto c = reader.read_u16();
        if (!c && !name.empty()) return name;
        require(c >= 32 && c <= 126);
        name.push_back(static_cast<char>(c));
    }
    throw std::runtime_error("Unterminated RT motion name.");
}

void read_bones(Bytes data, std::uint64_t offset, RtMotion& motion)
{
    auto root = table(data, offset, 16);
    const auto start = root.read_u64();
    require(start == offset + 16 && root.read_u64() == motion.bone_count);
    auto rows = table(data, start, 80u * motion.bone_count);
    std::set<std::string> names;
    for (unsigned i = 0; i < motion.bone_count; ++i)
    {
        auto name = name_at(data, rows.read_u64(), start + 80u * motion.bone_count);
        require(names.insert(name).second);
        const auto parent = rows.read_u64();
        std::int32_t index = -1;
        if (parent)
        {
            require(parent >= start && (parent - start) % 80 == 0 && (parent - start) / 80 < i);
            index = static_cast<std::int32_t>((parent - start) / 80);
        }
        rows.skip(52);
        motion.bones.push_back({std::move(name), index, rows.read_u32()});
        rows.skip(8);
    }
}

// MOT.492 embeds a motion-relative pointer table. Bound the fixed CLIP.43
// header and sequence rows only. Clip nodes and properties remain opaque.
void read_sequences(Bytes body, std::uint64_t minimum, RtMotion& motion, std::size_t& budget,
                    std::vector<std::uint64_t>& boundaries)
{
    const auto count = table(body, 116, 1).read_u8();
    if (!count) return;
    const auto start = table(body, 48, 8).read_u64();
    require(start >= minimum && count <= budget);
    budget -= count;
    auto offsets = table(body, start, 8u * count);
    auto next = start + 8u * count;
    while (!offsets.eof())
    {
        const auto at = offsets.read_u64();
        require(at >= next);
        auto entry = table(body, at, 40);
        entry.skip(8);
        const auto clip = entry.read_u64();
        const auto tracks = entry.read_u64();
        entry.skip(4);
        const auto rows = entry.read_u32();
        require(clip == at + 64 && tracks >= clip + 112 && rows <= budget);
        auto header = table(body, clip, 112);
        require(header.read_string(4) == "CLIP" && header.read_u32() == 43);
        auto ids = table(body, tracks, 28u * rows);
        boundaries.insert(boundaries.end(), {at, clip, tracks});
        budget -= rows;
        auto& sequence = motion.sequences.emplace_back();
        sequence.clip_offset = clip;
        while (!ids.eof())
        {
            sequence.track_ids.push_back(ids.read_i32());
            ids.skip(24);
        }
        next = tracks + 28u * rows;
    }
}

RtMotion read_motion(Bytes data, std::uint64_t offset, std::size_t& clips_left, std::size_t& bones_left,
                     std::size_t& sequences_left)
{
    auto header = table(data, 0, 128);
    require(header.read_u32() == 492 && header.read_string(4) == "mot " && header.read_u32() == 0);
    const auto size = header.read_u32();
    const auto skeleton = header.read_u64();
    const auto clips = header.read_u64();
    // In a list, a nonzero size ends before alignment padding. The aligned
    // skeleton offset can point exactly at the NEXT item. Never follow it.
    const bool local = offset == 0 || size == 0;
    const auto end = size ? std::uint64_t{size} : skeleton;
    require(end >= 128 && end <= data.size() && skeleton == ((end + 15) & ~std::uint64_t{15}));
    require(local || skeleton == data.size());
    const auto body = data.first(static_cast<std::size_t>(end));
    header.seek(88);
    const auto name = header.read_u64();
    RtMotion result{};
    result.offset = offset;
    result.frames = header.read_f32();
    header.seek(112);
    result.bone_count = header.read_u16();
    const auto count = header.read_u16();
    header.skip(4);
    result.fps = header.read_u16();
    require(std::isfinite(result.frames) && result.frames >= 0 && result.fps &&
            result.bone_count && result.bone_count <= 4096 && clips == 128 &&
            count && count <= result.bone_count && count <= clips_left);
    clips_left -= count;
    if (local)
    {
        require(result.bone_count <= bones_left);
        bones_left -= result.bone_count;
        read_bones(data, skeleton, result);
    }
    const auto first_track = clips + 12u * count;
    result.name = name_at(body, name, first_track);
    std::vector<std::uint64_t> boundaries{end};
    read_sequences(body, first_track, result, sequences_left, boundaries);
    result.animation_end = body.size();
    for (unsigned field = 32; field <= 88; field += 8)
    {
        const auto section = table(body, field, 8).read_u64();
        boundaries.push_back(section);
        if (section && section < result.animation_end)
            result.animation_end = static_cast<std::size_t>(section);
    }
    struct AxisRange { std::uint32_t start, bytes; };
    std::vector<AxisRange> axis_ranges;
    auto rows = table(body, clips, 12u * count);
    std::vector<bool> used(result.bone_count);
    while (!rows.eof())
    {
        const auto joint = rows.read_u16();
        const auto mask = rows.read_u8();
        const auto weight = rows.read_u8();
        const auto hash = rows.read_u32();
        const auto at = rows.read_u32();
        require(joint < result.bone_count && !used[joint] && mask && mask <= 7 && at >= first_track);
        used[joint] = true;
        if (local) require(result.bones[joint].hash == hash);
        result.clips.push_back({joint, mask, hash, at, weight});
        boundaries.push_back(at);
        auto tracks = table(body, at, 20u * std::popcount(mask));
        while (!tracks.eof())
        {
            const bool translation = (mask & 1u) && tracks.position() == 0;
            const auto tag = tracks.read_u32();
            const auto code = tag >> 20;
            const auto codec = (tag >> 12) & 255u;
            const auto keys = tracks.read_u32();
            const auto times = tracks.read_u32();
            const auto values = tracks.read_u32();
            const auto unpack = tracks.read_u32();
            require((code == 2 || code == 4) && keys && (times || keys == 1) &&
                    values >= first_track && values < end);
            if (times)
            {
                require(times >= first_track && times <= end && keys <= (end - times) / (code == 2 ? 1 : 2));
            }
            boundaries.insert(boundaries.end(), {times, values, unpack});
            if (translation && codec >= 0x41 && codec <= 0x43)
            {
                // One float per key plus three parameter floats, even on Z.
                // The same tags on quaternion channels have different layouts.
                require(unpack >= first_track && unpack < end && values < unpack &&
                        keys <= (unpack - values) / 4);
                axis_ranges.push_back({values, keys * 4});
                axis_ranges.push_back({unpack, 12});
            }
            else if (unpack) require(unpack >= first_track && unpack <= end - 32);
            ++result.track_count;
        }
    }
    if (!axis_ranges.empty())
    {
        std::sort(boundaries.begin(), boundaries.end());
        for (const auto& [start, bytes] : axis_ranges)
        {
            // The body end is always present and strictly greater than start.
            const auto next = std::upper_bound(boundaries.begin(), boundaries.end(), start);
            require(*next - start >= bytes);
        }
    }
    return result;
}
// Only the first MOT in pointer-table order can supply the shared rig.
// Resolve once per physical motion. Slot aliases do not create extra owners.
void bind_skeletons(RtMotionDirectory& directory)
{
    std::optional<std::size_t> first;
    for (std::size_t i = 0; i < directory.slots.size(); ++i)
    {
        const auto index = directory.slots[i].motion_index;
        if (!index) continue;
        if (!first) first = index;
        auto& motion = directory.motions[*index];
        if (!motion.first_slot) motion.first_slot = i;
    }
    using Status = RtSkeletonStatus;
    std::size_t owners = 0;
    for (std::size_t i = 0; i < directory.motions.size(); ++i)
    {
        auto& motion = directory.motions[i];
        if (motion.bones.empty()) continue;
        ++owners;
        motion.binding = Status::local;
        std::set<std::uint32_t> hashes;
        for (std::size_t j = 0; j < motion.bones.size(); ++j)
        {
            const auto& bone = motion.bones[j];
            // The reader has already checked that non-null parents precede their children.
            if (j && bone.parent < 0) motion.binding = Status::invalid_hierarchy;
            if (!hashes.insert(bone.hash).second) motion.binding = Status::duplicate_hash;
        }
        if (motion.binding == Status::local) motion.owner_index = i;
    }
    if (!first || !owners) return;
    const auto& owner = directory.motions[*first];
    for (auto& motion : directory.motions)
    {
        if (!motion.bones.empty()) continue;
        if (owners != 1) motion.binding = Status::ambiguous_owner;
        else if (owner.binding != Status::local) motion.binding = owner.binding;
        else if (motion.bone_count != owner.bones.size()) motion.binding = Status::count_mismatch;
        else if (!std::all_of(motion.clips.begin(), motion.clips.end(), [&](const auto& clip) {
            return owner.bones.at(clip.joint).hash == clip.hash;
        })) motion.binding = Status::hash_mismatch;
        else
        {
            motion.binding = Status::shared;
            motion.owner_index = *first;
        }
    }
}
} // namespace

const char* skeleton_status_name(RtSkeletonStatus status)
{
    using Status = RtSkeletonStatus;
    switch (status)
    {
    case Status::local: return "local";
    case Status::shared: return "shared";
    case Status::missing_owner: return "missing_owner";
    case Status::ambiguous_owner: return "ambiguous_owner";
    case Status::invalid_hierarchy: return "invalid_hierarchy";
    case Status::duplicate_hash: return "duplicate_hash";
    case Status::count_mismatch: return "count_mismatch";
    case Status::hash_mismatch: return "hash_mismatch";
    }
    throw std::runtime_error("Invalid skeleton status.");
}

RtMotionDirectory read_re3_rt_motion_directory(Bytes file)
{
    require(file.size() <= 128u << 20);
    RtMotionDirectory result;
    std::size_t clips_left = 1000000, bones_left = 65536, sequences_left = 1000000;
    BinaryReader header(file);
    const auto version = header.read_u32();
    if (version == 492)
    {
        result.motions.push_back(read_motion(file, 0, clips_left, bones_left, sequences_left));
        bind_skeletons(result);
        return result;
    }
    require(version == 524 && header.read_string(4) == "mlst" && header.read_u64() == 0);
    const auto pointers = header.read_u64();
    const auto indices = header.read_u64();
    const auto name = header.read_u64();
    const auto base = header.read_u64();
    const auto count = header.read_u32();
    require(count <= 65535 && pointers >= 52 && pointers <= file.size() &&
            indices >= pointers + count * 8 && indices <= file.size() && file.size() - indices == count * 72);
    const auto names = file.first(static_cast<std::size_t>(pointers));
    result.list_name = name_at(names, name, 52);
    if (base) result.base_list_path = name_at(names, base, 52);

    using Kind = RtMotionSlot::Kind;
    auto offsets = table(file, pointers, count * 8);
    auto rows = table(file, indices, count * 72);
    std::map<std::uint64_t, std::optional<std::size_t>> objects;
    while (!rows.eof())
    {
        const auto at = offsets.read_u64();
        require(rows.read_u64() == 0); // No override clips in this layout.
        const auto number = rows.read_u16();
        const auto switch_id = rows.read_u16();
        rows.skip(8);
        const auto type = rows.read_u8();
        rows.skip(2);
        require(rows.read_u8() == 0 && (type == 1 || (type == 2 && at)));
        rows.skip(48);
        if (at)
        {
            require(at % 16 == 0 && at >= pointers + count * 8 && at < indices);
            objects.try_emplace(at);
        }
        result.slots.push_back({!at ? Kind::empty : type == 1 ? Kind::motion : Kind::tree, number, at, {}, switch_id});
    }

    // Sort only the boundaries. Aliases refer to the same parsed object.
    for (auto it = objects.begin(); it != objects.end(); ++it)
    {
        const auto next = std::next(it);
        const auto end = next == objects.end() ? indices : next->first;
        const auto at = it->first;
        auto item = file.subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(end - at));
        BinaryReader tag(item);
        if (tag.read_u32() == 13 && tag.read_string(4) == "mtre")
        {
            require(item.size() >= 80);
            continue;
        }
        it->second = result.motions.size();
        result.motions.push_back(read_motion(item, at, clips_left, bones_left, sequences_left));
    }
    for (auto& slot : result.slots)
    {
        if (!slot.offset) continue;
        slot.motion_index = objects.at(slot.offset);
        require(slot.motion_index.has_value() == (slot.kind == Kind::motion));
    }
    bind_skeletons(result);
    return result;
}
} // namespace reclone::resource
