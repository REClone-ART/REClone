#pragma once

#include "reclone/render/re2_static_model.hpp"
#include "reclone/render/tex_document.hpp"
#include "reclone/resource/catalog.hpp"
#include "reclone/resource/game_profile.hpp"

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace reclone::render
{
struct Re3RtTextureResource
{
    std::string key;
    std::string streaming_key; // Set only after verifying the resident chain.
    // Missing, selected TEX.34 document, or RTEX.5 allocation descriptor.
    std::variant<std::monostate, TexDocument, resource::AssetHeader> data;
    std::size_t shared_levels = 0; // Across all images in the verified resident chain.
};

struct Re3RtMaterialTextures
{
    // One map per material in input order. Slot names index the unique resources.
    std::vector<std::map<std::string, std::size_t>> material_slots;
    std::vector<Re3RtTextureResource> resources;
};

// Pass canonical MDF2.21 references, an STM catalog and the authenticated RTEX
// layout table. Missing keys remain visible. Inconsistent present inputs throw.
// Decode the selected document on demand with decode_tex_slice.
[[nodiscard]] Re3RtMaterialTextures load_re3_rt_material_textures(
    std::span<const StaticMaterial> materials, resource::Catalog& catalog, std::string_view rtex_layouts);
} // namespace reclone::render
