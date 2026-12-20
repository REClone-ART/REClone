#pragma once

#include "reclone/render/re2_material_textures.hpp"

namespace reclone::render
{
struct PreviewSettings
{
    unsigned width = 960, height = 720;
    Position eye{0.58f, 0.60f, 1.f};
    Position light{-0.55f, 1.f, 0.5f};
    bool normal_mapping = true;
};

struct Preview
{
    unsigned width, height;
    std::vector<std::uint8_t> rgb; // Top to bottom, sRGB.
    std::size_t visible_samples = 0;
    std::vector<std::size_t> samples_by_material;
};

[[nodiscard]] Preview render_static(const Re2StaticModel &model, const Re2MaterialTextures &maps,
                                    const PreviewSettings &settings = {});
[[nodiscard]] std::vector<std::byte> encode_png(const Preview &frame);
} // namespace reclone::render
