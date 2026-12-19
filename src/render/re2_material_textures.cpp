#include "reclone/render/re2_material_textures.hpp"

#include <stdexcept>
#include <string_view>
#include <utility>

namespace reclone::render
{
namespace
{
constexpr auto root = resource::native_prefix(resource::PathRoot::X64);

Re2BoundTexture load(resource::Catalog& catalog, const std::string& key, std::size_t& remaining)
{
    if (!key.starts_with(root) || key.starts_with("natives/x64/streaming/") ||
        !key.ends_with(".tex.10") || resource::normalize_path(key, resource::PathRoot::X64) != key)
        throw std::runtime_error("Expected a canonical RE2 base texture key.");

    const auto base = catalog.resolve(key);
    if (!base.selected)
        throw std::runtime_error("Cannot resolve " + key + " (" + base.status + ").");
    const auto high = catalog.resolve("natives/x64/streaming/" + key.substr(root.size()));
    if (!high.selected && high.status != "missing")
        throw std::runtime_error("Cannot resolve " + high.key + " (" + high.status + ").");

    const auto size = [&](std::size_t index) {
        const auto bytes = catalog.entries().at(index).size;
        if (!bytes || bytes > (32u << 20))
            throw std::runtime_error("Empty or oversized RE2 material texture.");
        return static_cast<std::size_t>(bytes);
    };
    const auto base_size = size(*base.selected);
    const auto selected_size = high.selected ? size(*high.selected) : base_size;
    if (selected_size > remaining)
        throw std::runtime_error("RE2 material texture budget exceeded.");
    remaining -= selected_size;

    const auto low = catalog.read(*base.selected);
    const auto sibling = high.selected ? catalog.read(*high.selected) : nullptr;
    const auto streaming = sibling ? std::as_bytes(std::span(*sibling)) : std::span<const std::byte>{};
    auto texture = read_re2_texture(std::as_bytes(std::span(*low)), streaming);
    return {key, sibling ? high.key : std::string{}, std::move(texture)};
}
} // namespace

Re2MaterialTextures load_re2_material_textures(std::span<const StaticMaterial> materials,
                                              resource::Catalog& catalog)
{
    Re2MaterialTextures result;
    result.material_slots.reserve(materials.size());
    std::map<std::string, std::size_t> indices;
    // BC7 expands by at most 4x to RGBA8, including edge blocks and every mip.
    std::size_t remaining = 64u << 20;
    for (const auto& material : materials)
    {
        auto& bindings = result.material_slots.emplace_back();
        for (const auto& [slot, key] : material.textures)
        {
            if (slot != "BaseMetalMap" && slot != "NormalRoughnessMap") continue;
            const auto [it, inserted] = indices.try_emplace(key, result.textures.size());
            if (inserted) result.textures.push_back(load(catalog, key, remaining));
            const auto index = it->second;
            const auto expected = slot == "BaseMetalMap" ? 99u : 98u;
            if (result.textures[index].texture.dxgi_format != expected)
                throw std::runtime_error("Unexpected BC7 color space for " + slot + " in " + material.name);
            bindings.emplace(slot, index);
        }
    }
    return result;
}
} // namespace reclone::render
