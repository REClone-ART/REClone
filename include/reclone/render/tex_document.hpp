#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace reclone::render
{
// TEX.251111100 requires an explicit layout. Automatic uses the unambiguous
// version profile for other suffixes. Stored accepts raw mip records only.
enum class TexStorage { Automatic, Inline, Stored };

// Each level holds tight encoded rows including every depth slice.
// The record for (image, mip) is levels[image * mips + mip].
struct TexDocument
{
    std::uint32_t version, format, flags;
    std::uint16_t width, height, depth;
    std::uint8_t images, mips;
    bool cube;
    std::vector<std::vector<std::byte>> levels;
    TexStorage storage = TexStorage::Automatic;
    // Empty for tight files. Otherwise one entry per level containing
    // concatenated end-of-row bytes, preserved verbatim on replacement.
    std::vector<std::vector<std::byte>> row_padding{};
};

struct TexPixels
{
    std::uint32_t width, height;
    std::vector<std::uint8_t> rgba8;
    std::vector<float> rgba32f; // HDR only, preserving values outside [0,1].
};

[[nodiscard]] TexDocument read_tex(std::span<const std::byte> file, std::uint32_t version,
                                  TexStorage storage = TexStorage::Automatic);
[[nodiscard]] std::vector<std::byte> write_tex(const TexDocument& doc);

// The result owns metadata only. Offsets are absolute in the respective files.
struct TexArrayPair
{
    struct Level
    {
        std::uint32_t image, mip, companion_mip, width, height, pitch;
        std::size_t offset, companion_offset, size;
    };

    std::uint32_t version, format, images;
    std::uint32_t width, height, mips, flags;
    std::uint32_t companion_width, companion_height, companion_mips, companion_flags;
    std::vector<Level> levels; // Shared levels in image-major order.
};

// A single image uses the same layout with image index zero.
using TexPairLayout = TexArrayPair;

// Read-only single-image BC1 UNORM or BC7 UNORM/sRGB pairs in TEX.190820018
// and TEX.34 with three leading mips, plus the array profiles below.
// Shared levels must match exactly. Neither chain is selected or merged.
[[nodiscard]] TexPairLayout inspect_tex_pair_layout(
    std::span<const std::byte> resident, std::span<const std::byte> companion, std::uint32_t version);

// Neither suffix identifies the game. The caller selects the RE3 interpretation.
enum class Re3TexProfile : std::uint32_t { Legacy = 190820018, Rt = 34 };

struct TexDifferences
{
    std::uint32_t blocks{}, changed_blocks{}, pixels{}, changed_pixels{};
    std::array<std::uint32_t, 4> changed_channels{}, max_delta{}; // Raw R, G, B, A.
};

struct Re3TexComparison
{
    struct Chain
    {
        struct Level
        {
            std::uint32_t width, height, pitch;
            std::size_t offset, size; // Absolute byte range in this file.
        };
        std::uint32_t flags;
        std::vector<Level> levels;
    };

    std::uint32_t version, format, stored_type;
    std::optional<std::uint32_t> type_value; // Empty for unknown or sentinel values.
    std::string_view type_name; // Static profile label, empty if unknown.
    Chain resident, companion;
    std::uint32_t leading_mips; // First matching companion mip, independent of the count difference.
    // Both directories are complete. Differences and totals cover only the shared
    // range, pairing resident mip i with companion mip i + leading_mips.
    std::vector<TexDifferences> levels;
    TexDifferences totals;
};

// Compare complete single-image BC1 UNORM or BC7 UNORM/sRGB chains with one
// to three extra mips. Differences are data. Invalid inputs throw. No selection.
[[nodiscard]] Re3TexComparison compare_re3_tex_pair(
    std::span<const std::byte> resident, std::span<const std::byte> companion, Re3TexProfile profile);

// RE3 RT TEX.34, one BC7 UNORM image per file, equal counts N >= 2. The
// companion is twice as wide and tall. Its mip 0 and resident mip N-1 are
// validated but excluded from the N-1 comparisons. No chain is selected.
[[nodiscard]] Re3TexComparison compare_re3_rt_tex_overlap(
    std::span<const std::byte> resident, std::span<const std::byte> companion);

struct Re3TexArrayComparison
{
    // Both mip directories for each image, in file order. Each level keeps
    // its absolute offset in the original resident or companion file.
    std::vector<Re3TexComparison> images;
    TexDifferences totals;
};

// Explicit RE3 RT TEX.34 diagnostic for 32/64-image BC7 UNORM arrays.
// Each companion image has two leading mips. No merging or runtime selection.
[[nodiscard]] Re3TexArrayComparison compare_re3_rt_tex_array_pair(
    std::span<const std::byte> resident, std::span<const std::byte> companion);

// Nine-image BC4 UNORM with three leading mips in TEX.10, .190820018 or .34.
// Legacy versions also support 32/64-image BC7 UNORM with two leading mips.
[[nodiscard]] TexArrayPair inspect_tex_array_pair(
    std::span<const std::byte> resident, std::span<const std::byte> companion, std::uint32_t version);

// Keep the legacy entry point restricted to the two 32-byte header versions.
using LegacyTexArrayPair = TexArrayPair;
[[nodiscard]] LegacyTexArrayPair inspect_legacy_tex_array_pair(
    std::span<const std::byte> resident, std::span<const std::byte> companion, std::uint32_t version);

// Throws unless the larger document supplies one or two extra top mips per
// image and every shared encoded level matches. Does not merge the inputs.
void verify_tex34_pair(const TexDocument& resident, const TexDocument& companion);
// Build one 2D image and mip from tightly packed DXGI bytes. BC input must
// already be block encoded. Add zero row padding where the profile uses it.
[[nodiscard]] TexDocument create_tex_level(std::uint32_t version, std::uint32_t width,
                                           std::uint32_t height, std::uint32_t format,
                                           std::span<const std::byte> payload,
                                           TexStorage storage = TexStorage::Automatic);
// Replace one tight image-major level, preserving any physical row padding.
// Validation finishes before the document changes.
void replace_tex_level(TexDocument& doc, std::size_t index, std::span<const std::byte> payload);
[[nodiscard]] TexDocument create_re3_rgba8(std::uint32_t width, std::uint32_t height,
                                          std::span<const std::byte> pixels);
[[nodiscard]] TexPixels decode_tex_slice(const TexDocument& doc, unsigned image = 0,
                                         unsigned mip = 0, unsigned slice = 0);
} // namespace reclone::render
