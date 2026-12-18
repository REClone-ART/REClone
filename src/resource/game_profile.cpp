#include "reclone/resource/game_profile.hpp"
#include "reclone/core/binary_reader.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <stdexcept>

namespace reclone::resource
{
namespace
{
using Json = nlohmann::json;

Json table(std::string_view input)
{
    auto data = Json::parse(input);
    if (data.at("format") != 1) throw std::runtime_error("Unsupported metadata format.");
    return data;
}

// Resolve only the requested member. A derived header replaces the parent's
// whole header. The rest of the layout is outside this probe's scope.
const Json& inherited(const Json& families, const std::string& name, const char* member)
{
    auto key = name;
    for (std::size_t i = 0; i < families.size(); ++i)
    {
        const auto& layout = families.at(key);
        if (layout.contains(member)) return layout.at(member);
        key = layout.at("extends").get<std::string>();
    }
    throw std::runtime_error("Cyclic layout inheritance.");
}
} // namespace

HeaderMatch match_game_header(std::string_view kind, std::uint32_t version,
                              std::span<const std::byte> prefix, std::uintmax_t file_size,
                              std::string_view versions, std::string_view layouts,
                              std::string_view timeline_versions)
{
    if (prefix.size() < 8 || prefix.size() > file_size)
        throw std::runtime_error("Incomplete file header.");

    const auto rules = table(versions);
    const auto definitions = table(layouts);
    const auto& families = definitions.at("families");
    const auto key = std::to_string(version);
    HeaderMatch match{std::string(kind), version, true, {}, 0, {}};
    core::BinaryReader reader(prefix.first(8));
    if (kind == "clip")
    {
        if (reader.read_string(4) != "CLIP" || reader.read_u32() != version)
            throw std::runtime_error("CLIP signature or version mismatch.");
        const auto& rule = rules.at("versions").at(key);
        match.layout = rule.at("layout").get<std::string>();
        match.candidates = rule.at("games").get<std::vector<std::string>>();
        match.header_size = inherited(families, match.layout, "header_size").get<std::size_t>();
    }
    else
    {
        const auto& rule = rules.at("files").at(match.kind).at(key);
        const bool tree = rule.contains("tree");
        const auto family = rule.at(tree ? "tree" : "hfsm").get<std::uint32_t>();
        const auto& base = rules.at(tree ? "trees" : "hfsm").at(std::to_string(family));
        match.layout = rule.value("layout", base.at("layout").get<std::string>());
        match.candidates = base.at("games").get<std::vector<std::string>>();
        const auto& header = inherited(families, match.layout, "header");
        match.header_size = header.at("size").get<std::size_t>();
        match.version_in_header = kind != "bhvt" && kind != "fsmv2";
        bool magic_found = false, version_found = false;
        for (const auto& field : header.at("fields"))
        {
            if (field.is_object() && field.contains("const") && field.at("type") == "u32")
            {
                reader.seek(field.at("at").get<std::size_t>());
                if (field.at("const") != reader.read_u32())
                    throw std::runtime_error("Behavior file signature mismatch.");
                magic_found = true;
            }
            else if (field.is_array() && field.at(2) == "version" && field.at(1) == "u32")
            {
                reader.seek(field.at(0).get<std::size_t>());
                if (reader.read_u32() != version)
                    throw std::runtime_error("Behavior file version mismatch.");
                version_found = true;
            }
        }
        if (!magic_found || match.version_in_header != version_found)
            throw std::runtime_error("Incomplete header rules.");
        if (rule.contains("timeline"))
        {
            const auto timelines = table(timeline_versions);
            const auto& games = timelines.at("versions").at(rule.at("timeline").dump()).at("games");
            std::erase_if(match.candidates, [&](const auto& name) {
                return std::find(games.begin(), games.end(), name) == games.end();
            });
        }
    }
    if (match.header_size < 8 || file_size < match.header_size)
        throw std::runtime_error("File is shorter than the declared header.");
    if (match.candidates.empty()) throw std::runtime_error("No matching game profiles.");
    return match;
}
} // namespace reclone::resource
