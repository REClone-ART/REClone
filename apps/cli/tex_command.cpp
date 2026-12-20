#include "asset_io.hpp"
#include "tex_summary.hpp"
#include "sha256.hpp"
#include <nlohmann/json.hpp>
#include <iostream>

namespace reclone::cli
{
namespace
{
unsigned version(std::string_view name)
{
    if (name.ends_with(".tex.190820018")) return 190820018;
    if (name.ends_with(".tex.10")) return 10;
    if (name.ends_with(".tex.34")) return 34;
    throw std::runtime_error("Expected .tex.10, .tex.190820018 or .tex.34.");
}
}

nlohmann::json tex_summary(const render::TexDocument& doc)
{
    return {{"version", doc.version}, {"format", doc.format}, {"width", doc.width},
            {"height", doc.height}, {"depth", doc.depth}, {"images", doc.images},
            {"mips", doc.mips}, {"cube", doc.cube}, {"flags", doc.flags}};
}

void add_slice_digest(nlohmann::json& result, const render::TexPixels& image)
{
    result["slice_width"] = image.width;
    result["slice_height"] = image.height;
    if (image.rgba8.empty())
    {
        result["rgba32f_sha256"] = sha256({reinterpret_cast<const std::uint8_t*>(image.rgba32f.data()),
                                            image.rgba32f.size() * sizeof(float)});
    }
    else result["rgba8_sha256"] = sha256(image.rgba8);
}

int handle_tex(int argc, char* argv[])
{
    const std::string_view action = argc > 2 ? argv[2] : "";
    const bool create = action == "create-rgba8" && argc == 7;
    const bool copy = action == "copy" && argc == 5;
    const bool pair = action == "pair" && argc == 5;
    const bool replace = action == "replace" && argc == 7;
    if (!create && !copy && !pair && !replace && !(action == "inspect" && (argc == 4 || argc == 7)))
        throw std::runtime_error("Use tex inspect FILE [IMAGE MIP SLICE], pair LOW HIGH, copy FILE OUT, "
                                 "replace FILE INDEX RAW OUT or create-rgba8 RAW WIDTH HEIGHT OUT.");
    const auto source = user_io::read_file(argv[3], 128u << 20);
    const auto bytes = std::as_bytes(std::span(source));
    auto doc = create ? render::create_re3_rgba8(asset_index(argv[4]), asset_index(argv[5]), bytes)
                      : render::read_tex(bytes, version(argv[3]));
    if (replace)
    {
        auto& dst = doc.levels.at(asset_index(argv[4]));
        const auto raw = user_io::read_file(argv[5], dst.size());
        if (raw.size() != dst.size()) throw std::runtime_error("Wrong encoded level size.");
        std::ranges::copy(std::as_bytes(std::span(raw)), dst.begin());
    }
    const auto encoded = render::write_tex(doc);
    if (!create && !replace && !std::ranges::equal(encoded, bytes))
        throw std::runtime_error("TEX round trip differs.");
    auto result = tex_summary(doc);
    if (pair)
    {
        if (doc.version != 34 || version(argv[4]) != 34)
            throw std::runtime_error("Expected two TEX.34 inputs.");
        const auto other = user_io::read_file(argv[4], 128u << 20);
        const auto high = render::read_tex(std::as_bytes(std::span(other)), 34);
        render::verify_tex34_pair(doc, high);
        result["shared_levels"] = doc.levels.size();
        result["companion_width"] = high.width;
        result["companion_height"] = high.height;
    }
    else if (action == "inspect")
    {
        auto index = [&](int i) { return argc == 7 ? asset_index(argv[i]) : 0u; };
        const auto image = render::decode_tex_slice(doc, index(4), index(5), index(6));
        add_slice_digest(result, image);
    }
    else
    {
        const auto* dest = argv[argc-1];
        if (version(dest) != doc.version) throw std::runtime_error("Mismatched TEX output version.");
        publish_asset(dest, encoded, [&](auto file) {
            if (render::write_tex(render::read_tex(file, doc.version)) != encoded)
                throw std::runtime_error("TEX reopen mismatch.");
        });
        result["reopened"] = true;
    }
    std::cout << result.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
