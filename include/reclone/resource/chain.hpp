#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::resource
{
struct ChainSetting
{
    std::uint32_t id;
    std::optional<std::string> filter_path;
};

struct ChainCollision
{
    std::array<float, 3> position, pair_position;
    std::uint32_t joint_hash, pair_joint_hash;
    float radius, lerp;
    std::uint8_t shape;
    std::uint32_t filter_flags;
};

struct ChainNode
{
    float collision_radius;
    std::uint32_t constraint_joint_hash;
    std::uint8_t angle_mode, collision_shape;
};

struct ChainGroup
{
    std::string terminal_name;
    std::uint32_t terminal_hash, setting_id;
    std::vector<ChainNode> nodes;
};

// Directory only. Hashes and mode bytes are stored values, not resolved rig bindings.
struct ChainDirectory
{
    std::array<std::uint8_t, 10> header_bytes_94_103;
    std::vector<ChainSetting> settings;
    std::vector<ChainCollision> collisions;
    std::vector<ChainGroup> groups;
    std::uint8_t wind_count;
    std::vector<std::uint8_t> link_node_counts;
};

[[nodiscard]] ChainDirectory read_re2_chain_directory(std::span<const std::byte> file);

struct ChainJointMatch
{
    std::uint32_t hash;
    std::size_t candidates;
    std::optional<std::size_t> bone_index;
};

// One result per distinct nonzero joint hash. Only unique matches have a bone index.
[[nodiscard]] std::vector<ChainJointMatch> match_chain_joints(const ChainDirectory& chain,
                                                              std::span<const std::string_view> bone_names);
} // namespace reclone::resource
