#include "reclone/resource/game_profile.hpp"
#include "reclone/resource/mdf2_profile.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/resource/tex_profile.hpp"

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

namespace
{
std::uint64_t read_scalar(core::BinaryReader& reader, const std::string& kind)
{
    if (kind == "u8") return reader.read_u8();
    if (kind == "u16") return reader.read_u16();
    if (kind == "u32" || kind == "f32") return reader.read_u32();
    if (kind == "u64") return reader.read_u64();
    throw std::runtime_error("Unsupported header field representation.");
}

void check_padding(core::BinaryReader& reader, std::size_t until)
{
    if (until < reader.position() || until > reader.size())
        throw std::runtime_error("Invalid or overlapping header fields.");
    while (reader.position() < until)
        if (reader.read_u8() != 0)
            throw std::runtime_error("Nonzero header padding.");
}
} // namespace

// A filename version selects a family, never a unique game build.
AssetHeader read_legacy_render_header(std::string_view kind, std::uint32_t version,
                                      std::span<const std::byte> prefix, std::uintmax_t file_size)
{
    AssetHeader result{{std::string(kind), version, kind == "tex", {}, 0, {}}, {}};
    auto& match = result.match;
    std::uint32_t magic{};
    if (kind == "mesh")
    {
        magic = 0x4853454d; // MESH
        match.header_size = 136;
        match.layout = "mesh-legacy";
        if (version == 2109108288)
        {
            match.header_size = 128;
            match.layout = "mesh-rt";
            match.candidates = {"RE2RT", "RE3RT"};
        }
        if (version == 1808312334) match.candidates = {"RE2"};
        if (version == 1808282334) match.candidates = {"DMC5"};
        if (version == 1902042334) match.candidates = {"RE3", "RE Resistance"};
    }
    else if (kind == "tex")
    {
        magic = 0x00584554; // TEX
        const auto& profile = tex_profile(version);
        match.header_size = profile.header_size();
        switch (profile.layout)
        {
        case TexLayout::Legacy: match.layout = "tex-legacy"; break;
        case TexLayout::Inline: match.layout = version == 34 ? "tex-34" : "tex-inline"; break;
        case TexLayout::Stored: match.layout = "tex-stored"; break;
        case TexLayout::Shared: match.layout = "tex-shared"; break;
        }
        for (auto name : profile.candidates)
            if (!name.empty()) match.candidates.emplace_back(name);
    }
    else if (kind == "mdf2")
    {
        magic = 0x0046444d; // MDF
        match.header_size = 16;
        match.layout = "mdf2-" + std::to_string(version);
        if (version == 10) match.candidates = {"RE2", "DMC5"};
        if (version == 13) match.candidates = {"RE3", "RE Resistance"};
        // Multiple writer conventions can identify the same game.
        for (const auto& route : mdf2_routes)
            if (route.suffix == version &&
                std::ranges::find(match.candidates, route.candidate) == match.candidates.end())
                match.candidates.emplace_back(route.candidate);
    }
    if (match.candidates.empty()) throw std::runtime_error("Unsupported legacy render asset version.");
    if (prefix.size() < match.header_size || prefix.size() > file_size)
        throw std::runtime_error("Incomplete render asset header.");

    core::BinaryReader reader(prefix.first(match.header_size));
    if (reader.read_u32() != magic) throw std::runtime_error("Render asset signature mismatch.");
    const auto field = [&](const char* name, const char* type) {
        const auto offset = reader.position();
        const auto value = read_scalar(reader, type);
        result.fields.push_back({name, type, offset, value});
        return value;
    };

    if (kind == "mesh")
    {
        // Keep the observed internal version. Never replace it with a guess from the suffix.
        const bool rt = version == 2109108288;
        if (field("internal_version", "u32") != (rt ? 21041600u : 386270720u) ||
            field("file_size", "u32") != file_size)
            throw std::runtime_error("Mesh version or size mismatch.");
        field("lod_hash", "u32");
        field("flags", "u16");
        const auto names = field("name_count", "u16");
        field("light_map_raw", "u32");
        for (const auto name : {"lods_offset", "shadow_lods_offset", "occluder_mesh_offset",
                                "bones_offset", "normal_recalc_offset", "blend_shapes_offset",
                                "bounds_offset", "mesh_offset", "floats_offset", "material_indices_offset",
                                "bone_indices_offset", "blend_shape_indices_offset"})
        {
            const auto offset = field(name, "u64");
            if (offset && (offset < match.header_size || offset >= file_size))
                throw std::runtime_error("Invalid mesh section offset.");
        }
        const auto table = field("name_offsets_offset", "u64");
        if ((names && !table) || (table && (table < match.header_size || table > file_size ||
                                            names > (file_size - table) / 8)))
            throw std::runtime_error("Invalid mesh name table extent.");
        if (!rt) field("trailing_raw", "u64");
    }
    else if (kind == "tex")
    {
        if (field("internal_version", "u32") != version)
            throw std::runtime_error("Texture version mismatch.");
        for (const auto name : {"width", "height", "depth"})
        {
            const auto size = field(name, "u16");
            if (!size || size > 32767) throw std::runtime_error("Invalid legacy texture dimension.");
        }
        const bool modern = match.header_size == 40;
        const auto first = field(modern ? "image_count" : "mip_count", "u8");
        const auto second = field(modern ? "mip_header_bytes" : "image_count", "u8");
        // REasy packs 12+4 bits. REE-Lib uses two bytes. Accept the common range only.
        if (modern && second % 16)
            throw std::runtime_error("Unsupported TEX count encoding.");
        const auto images = modern ? first : second;
        const auto mips = modern ? second / 16 : first;
        const auto stride = tex_profile(version).layout == TexLayout::Stored ? 24u : 16u;
        if (!mips || !images || mips * images > (file_size - match.header_size) / stride)
            throw std::runtime_error("Invalid texture mip table extent.");
        field("dxgi_format", "u32");
        field("swizzle_raw", "u32");
        field("cubemap_marker", "u32");
        field("flags", "u32");
        if (modern) field("extension_raw", "u64");
    }
    else
    {
        // The signed 16-bit header revision is independent of the .mdf2 suffix.
        field("revision_raw", "u16");
        const auto count = field("material_count", "u16");
        const auto stride = mdf2_row_size(version);
        if (!stride || count > 32767 || count > (file_size - match.header_size) / stride)
            throw std::runtime_error("Invalid material table extent.");
        field("options_raw", "u64");
    }
    return result;
}

AssetHeader read_asset_header(std::string_view kind, std::uint32_t version,
                              std::span<const std::byte> prefix, std::string_view layouts,
                              std::string_view versions)
{
    const auto defs = table(layouts);
    const auto rules = versions.empty() ? Json::object() : table(versions);
    const auto key = std::to_string(version);
    AssetHeader result{{std::string(kind), version, true, {}, 0, {}}, {}};
    auto& match = result.match;
    Json header;
    if (kind == "mot" || kind == "motlist" || kind == "motpack")
    {
        const auto& row = rules.at(match.kind).at(key);
        const auto& motion = kind == "mot" ? row : rules.at("mot").at(row.at("mot").dump());
        match.candidates = motion.at("games").get<std::vector<std::string>>();
        match.layout = row.value("layout", std::string("motpack"));
        const auto& families = defs.at(match.kind);
        header = kind == "motpack" ? families.at("header") : inherited(families, match.layout, "header");
    }
    else if (kind == "mottree")
    {
        match.layout = rules.at("tree").at(key).get<std::string>();
        header = inherited(defs.at("tree"), match.layout, "header");
    }
    else if (kind == "jcns" || kind == "gui")
    {
        const auto& row = rules.at("versions").at(key);
        match.layout = row.at("layout").get<std::string>();
        match.candidates = row.at("games").get<std::vector<std::string>>();
        const auto& family = defs.at("families").at(match.layout);
        header = kind == "jcns" ? defs.at("header") : family.at("header");
    }
    else if (kind == "rtex")
    {
        match.layout = "rtex" + key;
        header = {{"size", defs.at("size")}, {"fields", defs.at("versions").at(key)}};
    }
    else if (kind == "jntexprgraph")
    {
        match.layout = "jexg" + key;
        header = defs.at("records").at("header");
    }
    else
    {
        throw std::runtime_error("Unsupported asset type.");
    }

    match.header_size = header.at("size").get<std::size_t>();
    if (match.header_size < 8 || match.header_size > prefix.size())
        throw std::runtime_error("File is shorter than the declared asset header.");
    core::BinaryReader reader(prefix.first(match.header_size));
    bool signature = false, stamped = false;
    for (const auto& descriptor : header.at("fields"))
    {
        const bool scalar = descriptor.is_array();
        const auto offset = (scalar ? descriptor.at(0) : descriptor.at("at")).get<std::size_t>();
        const auto type = (scalar ? descriptor.at(1) : descriptor.at("type")).get<std::string>();
        check_padding(reader, offset);
        if (!scalar)
        {
            const auto bits = read_scalar(reader, type);
            if (descriptor.contains("const"))
            {
                if (descriptor.at("const") != bits)
                    throw std::runtime_error("Asset header constant mismatch.");
                if (kind == "rtex" && offset == 4) stamped = bits == version;
                else signature = true;
            }
            else if (!descriptor.contains("zero") || bits != 0)
                throw std::runtime_error("Unexpected asset header field or nonzero reserved word.");
            continue;
        }
        const auto name = descriptor.at(2).get<std::string>();
        if (kind == "jntexprgraph" && name == "magic")
        {
            if (reader.read_string(4) != defs.at("versions").at(key).at("magic").get<std::string>())
                throw std::runtime_error("Joint expression graph signature mismatch.");
            signature = true;
            continue;
        }
        const auto bits = read_scalar(reader, type);
        if (name == "version") stamped = bits == version;
        result.fields.push_back({name, type, offset, bits});
    }
    check_padding(reader, match.header_size);
    if (!signature || !stamped)
        throw std::runtime_error("Asset header signature or version mismatch.");
    return result;
}
} // namespace reclone::resource
