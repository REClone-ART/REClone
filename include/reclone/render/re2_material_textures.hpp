#pragma once

#include "reclone/render/re2_static_model.hpp"
#include "reclone/render/re2_texture.hpp"
#include "reclone/resource/catalog.hpp"

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reclone::render
{
struct Re2BoundTexture
{
    std::string key;
    std::string streaming_key; // Empty if the base chain was selected.
    Re2Texture texture;
};

struct Re2MaterialTextures
{
    // Index by draw.material_slot, then by MDF slot name. Values index textures.
    std::vector<std::map<std::string, std::size_t>> material_slots;
    std::vector<Re2BoundTexture> textures;
};

// Resolve declared BaseMetalMap and NormalRoughnessMap slots against an explicit
// x64 catalog, plus available ATOS, sphere and mask textures. The result owns
// all mip data. Missing primary slots and invalid present files throw.
[[nodiscard]] Re2MaterialTextures load_re2_material_textures(
    std::span<const StaticMaterial> materials, resource::Catalog& catalog);
} // namespace reclone::render
