#include "asset_io.hpp"
#include "tex_summary.hpp"
#include "reclone/resource/tex_profile.hpp"
#include "sha256.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <optional>
#include <utility>

namespace reclone::cli
{
namespace
{
unsigned version(std::string_view name)
{
    const auto pos = name.rfind(".tex.");
    if (pos == name.npos) throw std::runtime_error("Expected a .tex.VERSION suffix.");
    const auto suffix = name.substr(pos + 5);
    if (suffix.empty() || suffix.front() == '0') throw std::runtime_error("Invalid TEX suffix.");
    return resource::tex_profile(asset_index(suffix)).version;
}

nlohmann::json pair_summary(const render::TexPairLayout& pair, bool show_layout)
{
    std::size_t shared_bytes = 0;
    for (const auto& level : pair.levels) shared_bytes += level.size;
    nlohmann::json result{
        {"version", pair.version}, {"format", pair.format}, {"images", pair.images},
        {"width", pair.width}, {"height", pair.height}, {"mips", pair.mips}, {"flags", pair.flags},
        {"companion_width", pair.companion_width}, {"companion_height", pair.companion_height},
        {"companion_mips", pair.companion_mips}, {"companion_flags", pair.companion_flags},
        {"leading_mips", pair.companion_mips - pair.mips}, {"shared_levels", pair.levels.size()},
        {"shared_bytes", shared_bytes}};
    if (show_layout)
    {
        auto levels = nlohmann::json::array();
        for (const auto& row : pair.levels)
            levels.push_back({{"image", row.image}, {"mip", row.mip}, {"companion_mip", row.companion_mip},
                              {"width", row.width}, {"height", row.height}, {"pitch", row.pitch},
                              {"offset", row.offset}, {"companion_offset", row.companion_offset},
                              {"size", row.size}});
        result["levels"] = std::move(levels);
    }
    return result;
}

void append_levels(nlohmann::json& levels, const render::Re3TexComparison::Chain& chain,
                   std::optional<std::size_t> image = std::nullopt)
{
    for (std::size_t mip = 0; mip < chain.levels.size(); ++mip)
    {
        const auto& row = chain.levels[mip];
        nlohmann::json level{{"width", row.width}, {"height", row.height}, {"pitch", row.pitch},
                             {"offset", row.offset}, {"size", row.size}};
        if (image)
        {
            level["image"] = *image;
            level["mip"] = mip;
        }
        levels.push_back(std::move(level));
    }
}

nlohmann::json differences(const render::TexDifferences& d)
{
    return {{"blocks", d.blocks}, {"changed_blocks", d.changed_blocks}, {"pixels", d.pixels},
            {"changed_pixels", d.changed_pixels}, {"changed_channels", d.changed_channels},
            {"max_delta", d.max_delta}};
}

nlohmann::json comparison_totals(const render::TexDifferences& totals)
{
    return {{"encoded_equal", totals.changed_blocks == 0}, {"decoded_equal", totals.changed_pixels == 0},
            {"totals", differences(totals)}};
}

nlohmann::json image_result(const render::Re3TexComparison& x)
{
    auto levels = nlohmann::json::array();
    for (std::size_t i = 0; i < x.levels.size(); ++i)
    {
        auto level = differences(x.levels[i]);
        level["mip"] = i;
        level["companion_mip"] = i + x.leading_mips;
        levels.push_back(std::move(level));
    }
    auto result = comparison_totals(x.totals);
    result["levels"] = std::move(levels);
    return result;
}

void add_metadata(nlohmann::json& result, std::string_view profile, const render::Re3TexComparison& x)
{
    result["profile"] = profile;
    result["version"] = x.version;
    result["format"] = x.format;
    result["stored_type"] = x.stored_type;
    result["type_value"] = x.type_value ? nlohmann::json(*x.type_value) : nullptr;
    result["type_name"] = x.type_value ? nlohmann::json(x.type_name) : nullptr;
    result["leading_mips"] = x.leading_mips;
    result["resident"] = {{"flags", x.resident.flags}, {"levels", nlohmann::json::array()}};
    result["companion"] = {{"flags", x.companion.flags}, {"levels", nlohmann::json::array()}};
}

enum class Comparison { Single, Array, Overlap };

nlohmann::json compare_chains(std::string_view profile, const char* low, const char* high, Comparison mode)
{
    using Profile = render::Re3TexProfile;
    if (mode == Comparison::Array && profile != "re3-rt")
        throw std::runtime_error("Expected re3-rt for array comparison.");
    if (mode == Comparison::Overlap && profile != "re3-rt")
        throw std::runtime_error("Expected re3-rt for overlap comparison.");
    if (profile != "re3-legacy" && profile != "re3-rt")
        throw std::runtime_error("Expected re3-legacy or re3-rt.");
    const auto selected = profile == "re3-legacy" ? Profile::Legacy : Profile::Rt;
    const auto suffix = static_cast<std::uint32_t>(selected);
    if (version(low) != suffix || version(high) != suffix)
        throw std::runtime_error("Both TEX suffixes must match the selected RE3 profile.");
    const auto a = user_io::read_file(low, 128u << 20);
    const auto b = user_io::read_file(high, 128u << 20);
    const auto resident = std::as_bytes(std::span(a));
    const auto companion = std::as_bytes(std::span(b));
    if (mode != Comparison::Array)
    {
        const bool overlap = mode == Comparison::Overlap;
        const auto x = overlap ? render::compare_re3_rt_tex_overlap(resident, companion)
                               : render::compare_re3_tex_pair(resident, companion, selected);
        nlohmann::json result;
        if (overlap) result["overlap"] = image_result(x);
        else result = image_result(x);
        add_metadata(result, profile, x);
        append_levels(result["resident"]["levels"], x.resident);
        append_levels(result["companion"]["levels"], x.companion);
        if (overlap)
        {
            result["resident"]["mips"] = x.resident.levels.size();
            result["companion"]["mips"] = x.companion.levels.size();
            result["resident"]["unmatched_mip"] = x.levels.size();
            result["companion"]["unmatched_mip"] = 0;
        }
        return result;
    }
    const auto array = render::compare_re3_rt_tex_array_pair(resident, companion);
    auto result = comparison_totals(array.totals);
    const auto& first = array.images.front();
    add_metadata(result, profile, first);
    result["images"] = array.images.size();
    result["resident"]["mips"] = first.resident.levels.size();
    result["companion"]["mips"] = first.companion.levels.size();
    auto images = nlohmann::json::array();
    for (std::size_t i = 0; i < array.images.size(); ++i)
    {
        const auto& x = array.images[i];
        append_levels(result["resident"]["levels"], x.resident, i);
        append_levels(result["companion"]["levels"], x.companion, i);
        auto image = image_result(x);
        image["image"] = i;
        images.push_back(std::move(image));
    }
    result["image_results"] = std::move(images);
    return result;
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
    if (action == "compare" || action == "compare-array" || action == "compare-overlap")
    {
        const auto mode = action == "compare-overlap" ? Comparison::Overlap :
                          action == "compare-array" ? Comparison::Array : Comparison::Single;
        if (argc != 7 || std::string_view(argv[5]) != "--profile")
        {
            if (mode == Comparison::Overlap)
                throw std::runtime_error("Use tex compare-overlap LOW HIGH --profile re3-rt.");
            if (mode == Comparison::Array)
                throw std::runtime_error("Use tex compare-array LOW HIGH --profile re3-rt.");
            throw std::runtime_error("Use tex compare LOW HIGH --profile <re3-legacy|re3-rt>.");
        }
        std::cout << compare_chains(argv[6], argv[3], argv[4], mode).dump(2) << '\n';
        return 0;
    }
    auto storage = render::TexStorage::Automatic;
    if (argc >= 6 && std::string_view(argv[argc - 2]) == "--storage")
    {
        const std::string_view choice = argv[argc - 1];
        if (choice == "inline") storage = render::TexStorage::Inline;
        else if (choice == "stored") storage = render::TexStorage::Stored;
        else throw std::runtime_error("Expected --storage inline or --storage stored.");
        argc -= 2;
    }
    const bool rgba = action == "create-rgba8" && argc == 7;
    const bool create = rgba || (action == "create-level" && argc == 8);
    const bool copy = action == "copy" && argc == 5;
    const bool show_layout = action == "pair" && argc == 6 && std::string_view(argv[5]) == "--layout";
    const bool pair = action == "pair" && (argc == 5 || show_layout);
    const bool replace = action == "replace" && argc == 7;
    if (!create && !copy && !pair && !replace && !(action == "inspect" && (argc == 4 || argc == 7)))
        throw std::runtime_error("Use tex inspect FILE [IMAGE MIP SLICE], pair LOW HIGH [--layout], "
                                 "compare LOW HIGH --profile <re3-legacy|re3-rt>, "
                                 "compare-array LOW HIGH --profile re3-rt, "
                                 "compare-overlap LOW HIGH --profile re3-rt, copy FILE OUT, "
                                 "replace FILE INDEX RAW OUT, create-rgba8 RAW WIDTH HEIGHT OUT or "
                                 "create-level RAW WIDTH HEIGHT DXGI OUT.");
    const auto suffix = version(create ? argv[argc - 1] : argv[3]);
    const bool shared = resource::tex_profile(suffix).layout == resource::TexLayout::Shared;
    if (shared != (storage != render::TexStorage::Automatic))
        throw std::runtime_error("Append --storage inline or --storage stored for TEX.251111100 only.");
    if (pair && version(argv[4]) != suffix)
        throw std::runtime_error("Mismatched TEX pair versions.");
    const bool legacy_pair = pair && (suffix == 10 || suffix == 190820018);
    if (pair && !legacy_pair && suffix != 34)
        throw std::runtime_error("Expected two TEX.10, TEX.190820018 or TEX.34 inputs.");
    const auto source = user_io::read_file(argv[3], 128u << 20);
    const auto bytes = std::as_bytes(std::span(source));
    if (legacy_pair || show_layout)
    {
        const auto other = user_io::read_file(argv[4], 128u << 20);
        const auto info = render::inspect_tex_pair_layout(bytes, std::as_bytes(std::span(other)), suffix);
        std::cout << pair_summary(info, show_layout).dump(2) << '\n';
        return 0;
    }
    auto doc = create ? render::create_tex_level(suffix, asset_index(argv[4]), asset_index(argv[5]),
                                                  rgba ? 28u : asset_index(argv[6]), bytes, storage)
                      : render::read_tex(bytes, suffix, storage);
    if (replace)
    {
        const auto index = asset_index(argv[4]);
        const auto raw = user_io::read_file(argv[5], doc.levels.at(index).size());
        render::replace_tex_level(doc, index, std::as_bytes(std::span(raw)));
    }
    const auto encoded = render::write_tex(doc);
    if (!create && !replace && !std::ranges::equal(encoded, bytes))
        throw std::runtime_error("TEX round trip differs.");
    auto result = tex_summary(doc);
    result["storage"] = doc.storage == render::TexStorage::Stored ? "stored" : "inline";
    result["padded_rows"] = !doc.row_padding.empty();
    if (pair)
    {
        const auto other = user_io::read_file(argv[4], 128u << 20);
        const auto companion = std::as_bytes(std::span(other));
        const auto high = render::read_tex(companion, 34);
        // The general TEX.34 verifier still accepts only one or two leading mips.
        if (high.mips == doc.mips + 3)
        {
            std::cout << pair_summary(render::inspect_tex_pair_layout(bytes, companion, 34), false).dump(2) << '\n';
            return 0;
        }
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
            if (render::write_tex(render::read_tex(file, doc.version, doc.storage)) != encoded)
                throw std::runtime_error("TEX reopen mismatch.");
        });
        result["reopened"] = true;
    }
    std::cout << result.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
