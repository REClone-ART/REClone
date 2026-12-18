#pragma once

#include "reclone/rsz/re3_v16.hpp"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reclone::scene
{
// IDs index the RSZ object table, whose values index the instance table.
// Preserve each space separately. A parent or prefab of -1 means absent.
struct GameObject
{
    std::array<std::uint8_t, 16> guid;
    std::int32_t id;
    std::int32_t parent;
    std::uint16_t component_count;
    std::uint16_t unknown;
    std::int32_t prefab;
};

struct Folder
{
    std::int32_t id;
    std::int32_t parent;
};

struct ScenePath
{
    // Absolute byte offset, including for RSZ-relative UserData pointers.
    // Zero denotes an absent pointer. Paths are observations only.
    std::size_t file_offset = 0;
    std::string utf8;
};

struct Prefab
{
    ScenePath path;
    std::int32_t parent;
};

struct OuterUserData
{
    std::uint32_t hash;
    std::uint32_t crc;
    ScenePath path;
};

struct ExternalUserData
{
    std::uint32_t instance;
    std::uint32_t hash;
    ScenePath path;
};

struct Re3Scene
{
    std::vector<GameObject> objects;
    std::vector<Folder> folders;
    std::vector<ScenePath> resources;
    std::vector<Prefab> prefabs;
    std::vector<OuterUserData> userdata;
    std::vector<ExternalUserData> external;
    std::size_t component_count = 0;
    std::size_t unclaimed_slots = 0;
    std::size_t folder_offset = 0;
    std::size_t resource_offset = 0;
    std::size_t prefab_offset = 0;
    std::size_t userdata_offset = 0;

    // Concatenating prefix and rsz.raw_data recovers the complete input.
    std::vector<std::uint8_t> prefix;
    rsz::RszDocument rsz;
    [[nodiscard]] std::size_t rsz_offset() const noexcept { return prefix.size(); }
};

struct SceneError
{
    std::string code;
    std::string section;
    std::size_t file_offset;
    std::string message;
};

struct SceneReadResult
{
    std::optional<Re3Scene> document;
    std::optional<SceneError> error;
    [[nodiscard]] bool succeeded() const noexcept { return document.has_value(); }
};

// Explicit non-RT RE3 SCN.20 structural profile. No field decoding.
class Re3SceneReader
{
public:
    static constexpr std::size_t header_size = 64;
    static constexpr std::size_t max_file_bytes = rsz::re3_file_limit;
    static constexpr std::size_t max_path_units = 4096;
    static constexpr std::size_t max_total_path_units = 2u * 1024u * 1024u;
    [[nodiscard]] SceneReadResult read(std::span<const std::uint8_t> input) const;
};
} // namespace reclone::scene
