#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::resource
{
// Candidate labels refer to the supplied tables. A match does not establish
// game identity, payload validity or permission to write a resource.
struct HeaderMatch
{
    std::string kind;
    std::uint32_t version;
    bool version_in_header;
    std::string layout;
    std::size_t header_size;
    std::vector<std::string> candidates;
};

// Pass authenticated JSON tables and at least the first eight file bytes.
// The tree ID in BHVT/FSMv2 is never interpreted as a file version.
// Throws on unsupported layouts, mismatched versions or truncated headers.
[[nodiscard]] HeaderMatch match_game_header(
    std::string_view kind, std::uint32_t version, std::span<const std::byte> prefix,
    std::uintmax_t file_size, std::string_view versions, std::string_view layouts,
    std::string_view timeline_versions = {});

struct HeaderField
{
    std::string name;
    std::string type;
    std::size_t offset;
    std::uint64_t bits; // Raw little-endian value. Includes exact f32 bits.
};

struct AssetHeader
{
    HeaderMatch match;
    std::vector<HeaderField> fields;
};

// Inspect a fixed legacy MESH, TEX or MDF2 header without following offsets.
// version is the filename suffix. Only TEX repeats that number in the header.
[[nodiscard]] AssetHeader read_legacy_render_header(
    std::string_view kind, std::uint32_t version, std::span<const std::byte> prefix,
    std::uintmax_t file_size);

// Supply authenticated layout tables and the complete header prefix.
// The shared MOTTree, RTEX and joint graph layouts have no game list.
// File-relative offsets are reported as data and never dereferenced.
[[nodiscard]] AssetHeader read_asset_header(
    std::string_view kind, std::uint32_t version, std::span<const std::byte> prefix,
    std::string_view layouts, std::string_view versions = {});
} // namespace reclone::resource
