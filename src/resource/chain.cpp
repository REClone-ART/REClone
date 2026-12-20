#include "reclone/resource/chain.hpp"
#include "reclone/core/binary_reader.hpp"
#include "../core/utf16.hpp"
#include "name_hash.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
using core::BinaryReader;
constexpr std::size_t header_size = 104;

void check(bool valid, const char* message)
{
    if (!valid)
        throw std::runtime_error(message);
}

// All offsets are absolute. Empty tables in retail files can point at the
// next table or EOF. Only nonempty spans own bytes.
class Regions
{
    std::span<const std::byte> file;
    std::map<std::size_t, std::size_t> ends;
    std::map<std::uint64_t, std::string> strings;

public:
    explicit Regions(std::span<const std::byte> bytes) : file(bytes) {}

    BinaryReader table(std::uint64_t offset, std::size_t count, std::size_t stride)
    {
        check(offset <= file.size(), "CHAIN.21 offset outside file.");
        const auto start = static_cast<std::size_t>(offset);
        if (!count)
            return BinaryReader(file.subspan(start, 0));
        check(start >= header_size && count <= (file.size() - start) / stride,
              "Invalid CHAIN.21 table bounds.");
        const auto end = start + count * stride;
        const auto next = ends.lower_bound(start);
        check((next == ends.end() || next->first >= end) &&
                  (next == ends.begin() || std::prev(next)->second <= start),
              "Overlapping CHAIN.21 regions.");
        ends.emplace_hint(next, start, end);
        return BinaryReader(file.subspan(start, end - start));
    }

    std::string text(std::uint64_t offset)
    {
        if (const auto it = strings.find(offset); it != strings.end())
            return it->second;
        check(offset >= header_size && offset < file.size() && offset % 2 == 0,
              "Invalid CHAIN.21 string offset.");
        BinaryReader reader(file.subspan(static_cast<std::size_t>(offset)));
        auto value = core::detail::read_utf16_z(
            [&]() {
                check(reader.position() < 2048, "Unterminated CHAIN.21 string.");
                const auto unit = reader.read_u16();
                check(!unit || unit >= 32, "Invalid CHAIN.21 string.");
                return unit;
            },
            [](const char* error) { throw std::runtime_error(error); });
        check(!value.empty(), "Empty CHAIN.21 name.");
        table(offset, reader.position(), 1);
        strings.emplace(offset, value);
        return value;
    }
};

float number(BinaryReader& reader)
{
    const auto value = reader.read_f32();
    check(std::isfinite(value), "Non-finite CHAIN.21 value.");
    return value;
}
} // namespace

ChainDirectory read_re2_chain_directory(std::span<const std::byte> file)
{
    check(file.size() >= header_size, "Truncated CHAIN.21 header.");
    BinaryReader header(file.first(header_size));
    check(header.read_u32() == 21 && header.read_string(4) == "chan", "Expected CHAIN.21.");
    header.skip(8);
    check(header.read_u64() == 0, "Unsupported CHAIN.21 collision attribute extension.");
    const auto collision_at = header.read_u64();
    check(header.read_u64() == 0, "Unsupported CHAIN.21 extra data.");
    const auto group_at = header.read_u64();
    const auto link_at = header.read_u64();
    const auto setting_at = header.read_u64();
    const auto wind_at = header.read_u64();

    ChainDirectory result{};
    Regions regions(file);
    auto groups = regions.table(group_at, header.read_u8(), 48);
    auto settings = regions.table(setting_at, header.read_u8(), 128);
    auto collisions = regions.table(collision_at, header.read_u8(), 56);
    result.wind_count = header.read_u8();
    regions.table(wind_at, result.wind_count, 184);
    auto links = regions.table(link_at, header.read_u8(), 32);

    // Upstream readers disagree on the start of the hit flags.
    header.seek(94);
    for (auto& byte : result.header_bytes_94_103)
        byte = header.read_u8();

    while (!settings.eof())
    {
        BinaryReader row(settings.read_bytes(128));
        ChainSetting setting{};
        if (const auto path = row.read_u64())
            setting.filter_path = regions.text(path);
        row.seek(24);
        setting.id = row.read_u32();
        result.settings.push_back(std::move(setting));
    }

    while (!collisions.eof())
    {
        BinaryReader row(collisions.read_bytes(56));
        check(row.read_u64() == 0, "Unsupported CHAIN.21 collision subtable.");
        ChainCollision collision{};
        for (auto& value : collision.position)
            value = number(row);
        for (auto& value : collision.pair_position)
            value = number(row);
        collision.joint_hash = row.read_u32();
        collision.pair_joint_hash = row.read_u32();
        collision.radius = number(row);
        collision.lerp = number(row);
        collision.shape = row.read_u8();
        row.skip(1);
        // Some readers treat the high byte as padding and others as part of the count.
        check(row.read_u16() == 0, "Unsupported CHAIN.21 collision subcount.");
        collision.filter_flags = row.read_u32();
        result.collisions.push_back(collision);
    }

    while (!groups.eof())
    {
        BinaryReader row(groups.read_bytes(48));
        ChainGroup group{};
        group.terminal_name = regions.text(row.read_u64());
        const auto node_at = row.read_u64();
        group.setting_id = row.read_u32();
        auto nodes = regions.table(node_at, row.read_u8(), 64);
        row.seek(24);
        group.terminal_hash = row.read_u32();
        while (!nodes.eof())
        {
            BinaryReader node(nodes.read_bytes(64));
            node.seek(32);
            const auto radius = number(node);
            node.seek(52);
            const auto hash = node.read_u32();
            node.seek(60);
            group.nodes.push_back({radius, hash, node.read_u8(), node.read_u8()});
        }
        result.groups.push_back(std::move(group));
    }

    while (!links.eof())
    {
        BinaryReader row(links.read_bytes(32));
        const auto offset = row.read_u64();
        row.seek(28);
        const auto count = row.read_u8();
        regions.table(offset, count, 8);
        result.link_node_counts.push_back(count);
    }
    return result;
}

std::vector<ChainJointMatch> match_chain_joints(const ChainDirectory& chain,
                                                std::span<const std::string_view> bone_names)
{
    std::map<std::uint32_t, ChainJointMatch> matches;
    const auto request = [&](std::uint32_t hash) {
        if (hash)
            matches.try_emplace(hash, ChainJointMatch{hash, 0, std::nullopt});
    };
    for (const auto& group : chain.groups)
    {
        request(group.terminal_hash);
        for (const auto& node : group.nodes)
            request(node.constraint_joint_hash);
    }
    for (const auto& collision : chain.collisions)
    {
        request(collision.joint_hash);
        request(collision.pair_joint_hash);
    }
    for (std::size_t i = 0; i < bone_names.size(); ++i)
    {
        const auto name = bone_names[i];
        check(!name.empty() &&
                  std::all_of(name.begin(), name.end(), [](unsigned char c) { return c >= 32 && c <= 126; }),
              "Expected an ASCII mesh joint name.");
        const auto it = matches.find(detail::hash_ascii_utf16le(name, false));
        if (it == matches.end())
            continue;
        auto& match = it->second;
        if (++match.candidates == 1)
            match.bone_index = i;
        else
            match.bone_index.reset();
    }
    std::vector<ChainJointMatch> result;
    for (const auto& entry : matches)
        result.push_back(entry.second);
    return result;
}
} // namespace reclone::resource
