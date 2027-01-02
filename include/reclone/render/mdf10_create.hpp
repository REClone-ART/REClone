#pragma once

#include "reclone/resource/mdf2_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reclone::render
{
// Preserve descriptor order and original unversioned path spelling. The
// semantic reader's normalized resource keys are not serialized paths.
struct Mdf10Texture
{
    std::string name, path;
};

struct Mdf10Property
{
    std::string name;
    std::vector<float> values;
};

struct Mdf10Material
{
    std::string name, master_path;
    std::uint32_t shader_type{}, flags{};
    std::vector<Mdf10Texture> textures;
    std::vector<Mdf10Property> properties;
};

// New revision-1 files only. Recomputes hashes, offsets and zero padding.
// Use write_legacy_mdf2_parameter to preserve an existing document.
[[nodiscard]] std::vector<std::byte> create_mdf10(
    std::span<const Mdf10Material> materials, resource::Mdf2Profile profile);
} // namespace reclone::render
