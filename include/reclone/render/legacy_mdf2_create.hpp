#pragma once

#include "reclone/render/mdf10_create.hpp"

namespace reclone::render
{
// The ordered input fields are shared. Keep the existing MDF2.10 types
// and entry point intact for callers that already use them.
using LegacyMdfTexture = Mdf10Texture;
using LegacyMdfProperty = Mdf10Property;
using LegacyMdfMaterial = Mdf10Material;

// RE3 legacy only. New files have zero texture extensions and property
// locks. A single named material may have both descriptor lists empty.
[[nodiscard]] std::vector<std::byte> create_mdf13(
    std::span<const LegacyMdfMaterial> materials, resource::Mdf2Profile profile);
} // namespace reclone::render
