#include "reclone/render/re3_render_profile.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <stdexcept>

namespace reclone::render
{
namespace
{
using Json = nlohmann::json;

Json table(std::string_view bytes, unsigned format)
{
    auto data = Json::parse(bytes);
    const auto& game = data.at("game");
    if ((game != "RE3" && game != "re3") || data.at("resource_version") != 1905100741 ||
        data.at("format") != format)
        throw std::runtime_error("Mismatched RE3 render table.");
    return data;
}
} // namespace

Re3RenderProfile Re3RenderProfile::parse(std::string_view textures, std::string_view surfaces,
                                         std::string_view display, std::string_view subsurface)
{
    Re3RenderProfile out;
    const auto texture = table(textures, 1);
    for (const auto& [code, row] : texture.at("kinds").items())
        out.kinds.emplace(code, TextureKind{row.at("type").get<std::string>(), row.value("lanes", "")});

    const auto surface = table(surfaces, 5);
    for (const auto& row : surface.at("targets"))
    {
        const auto purpose = row.at("purpose").get<std::string>();
        const auto index = row.at("target").get<unsigned>();
        if (out.surface(purpose, index)) throw std::runtime_error("Duplicate render target.");
        out.targets.push_back({purpose, index, row.at("slot").get<std::string>(),
                               row.at("read_as").get<std::vector<std::string>>(), {}, {}});
    }
    for (const auto& row : surface.at("formats"))
    {
        // Forward and G-buffer targets reuse the same numeric indices.
        const auto purpose = row.at("purpose").get<std::string>();
        const auto index = row.at("target").get<unsigned>();
        auto target = std::find_if(out.targets.begin(), out.targets.end(), [&](const auto& item) {
            return item.purpose == purpose && item.index == index;
        });
        if (target == out.targets.end()) throw std::runtime_error("Missing surface target.");
        auto& format = row.at("blending").get<bool>() ? target->blended_format : target->unblended_format;
        if (format) throw std::runtime_error("Duplicate surface format.");
        format = row.at("format").get<unsigned>();
    }

    const auto response = table(display, 1);
    std::size_t channel = 0;
    for (const auto name : {"r", "g", "b"})
    {
        const auto& levels = response.at("levels").at(name);
        if (!levels.is_array() || levels.size() != 256)
            throw std::runtime_error("Expected 256 display levels per channel.");
        levels.get_to(out.levels_[channel++]);
    }
    const auto profile = table(subsurface, 2);
    out.sss = {profile.at("path").get<std::string>(), profile.at("file").at("record").get<unsigned>(),
               profile.at("bake").at("slots").get<unsigned>(), profile.at("records").size()};
    return out;
}

std::array<double, 3> Re3RenderProfile::response(std::array<std::uint8_t, 3> rgb) const
{
    return {levels_[0][rgb[0]], levels_[1][rgb[1]], levels_[2][rgb[2]]};
}

const SurfaceTarget* Re3RenderProfile::surface(std::string_view purpose, unsigned index) const
{
    for (const auto& target : targets)
        if (target.purpose == purpose && target.index == index) return &target;
    return nullptr;
}
} // namespace reclone::render
