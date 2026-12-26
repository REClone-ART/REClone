#include "reclone/render/re3_rt_material_textures.hpp"

#include <bit>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace reclone::render
{
namespace
{
constexpr auto prefix = resource::native_prefix(resource::PathRoot::Stm);

resource::Match resolve(resource::Catalog& catalog, const std::string& key)
{
    auto match = catalog.resolve(key);
    if (!match.selected && match.status != "missing")
        throw std::runtime_error("Cannot resolve " + key + " (" + match.status + ").");
    return match;
}

resource::AssetHeader descriptor(std::span<const std::byte> bytes, std::string_view layouts)
{
    auto header = resource::read_asset_header("rtex", 5, bytes, layouts);
    for (const auto& field : header.fields)
    {
        const auto& name = field.name;
        if ((name == "Width" || name == "Height" || name == "ArraySizeOrDepth") && !field.bits)
            throw std::runtime_error("Empty RTEX.5 allocation dimension.");
        if ((name == "TextureCube" || name == "MipChain" || name == "RenderTargetView" ||
             name == "UnorderedAccessView") && field.bits > 1)
            throw std::runtime_error("Invalid RTEX.5 flag.");
        if (field.type == "f32" && !std::isfinite(std::bit_cast<float>(std::uint32_t(field.bits))))
            throw std::runtime_error("Nonfinite RTEX.5 rate.");
    }
    return header;
}

Re3RtTextureResource load(resource::Catalog& catalog, const std::string& key,
                          std::string_view layouts, std::size_t& remaining)
{
    const bool target = key.ends_with(".rtex.5");
    if (!key.starts_with(prefix) || key.starts_with("natives/stm/streaming/") ||
        (!target && !key.ends_with(".tex.34")) || resource::normalize_path(key) != key)
        throw std::runtime_error("Expected a canonical RE3 RT material texture key.");

    const auto read = [&](std::size_t index) {
        const auto size = catalog.entries().at(index).size;
        if (!size || size > remaining || (target && size != 64))
            throw std::runtime_error("Invalid RT resource size or material byte budget exceeded.");
        remaining -= static_cast<std::size_t>(size);
        return catalog.read(index);
    };
    Re3RtTextureResource result{key, {}, {}};
    const auto base = resolve(catalog, key);
    if (target)
    {
        if (base.selected)
        {
            const auto bytes = read(*base.selected);
            result.data = descriptor(std::as_bytes(std::span(*bytes)), layouts);
        }
        return result;
    }

    // A valid resident key can leave no room for an optional streaming prefix.
    resource::Match high{};
    if (key.size() + std::string_view("streaming/").size() <= resource::max_key_bytes)
        high = resolve(catalog, "natives/stm/streaming/" + key.substr(prefix.size()));
    if (!base.selected)
    {
        if (high.selected)
            throw std::runtime_error("Streaming TEX.34 has no resident file.");
        return result;
    }

    const auto document = [&](std::size_t index) {
        const auto bytes = read(index);
        return read_tex(std::as_bytes(std::span(*bytes)), 34);
    };
    auto selected = document(*base.selected);
    if (high.selected)
    {
        auto companion = document(*high.selected);
        verify_tex34_pair(selected, companion);
        result.streaming_key = high.key;
        result.shared_levels = selected.levels.size();
        selected = std::move(companion);
    }
    result.data = std::move(selected);
    return result;
}
} // namespace

Re3RtMaterialTextures load_re3_rt_material_textures(std::span<const StaticMaterial> materials,
                                                    resource::Catalog& catalog, std::string_view layouts)
{
    Re3RtMaterialTextures result;
    std::map<std::string, std::size_t> indices;
    std::size_t remaining = 128u << 20;
    for (const auto& material : materials)
    {
        auto& bindings = result.material_slots.emplace_back();
        for (const auto& [slot, key] : material.textures)
        {
            const auto [it, inserted] = indices.try_emplace(key, result.resources.size());
            if (inserted)
            {
                try
                {
                    result.resources.push_back(load(catalog, key, layouts, remaining));
                }
                catch (const std::runtime_error& error)
                {
                    throw std::runtime_error(key + " (" + slot + " in " + material.name + "): " + error.what());
                }
            }
            bindings.emplace(slot, it->second);
        }
    }
    return result;
}
} // namespace reclone::render
