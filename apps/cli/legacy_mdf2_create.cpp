#include "asset_io.hpp"
#include "reclone/render/legacy_mdf2_create.hpp"
#include "reclone/render/mdf2.hpp"

#include <nlohmann/json.hpp>
#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <limits>
#include <set>
#include <string>
#include <string_view>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;

Json parse_spec(std::span<const std::uint8_t> data)
{
    if (std::ranges::find(data, 0) != data.end()) throw std::runtime_error("NUL in MDF2 JSON.");
    // The deepest value is a property component. Bound the DOM even for
    // invalid specs and catch duplicate keys before the parser replaces them.
    std::array<std::set<std::string>, 7> keys;
    unsigned events = 0;
    return Json::parse(data.begin(), data.end(), [&](int depth, Json::parse_event_t event, Json& value) {
        using Event = Json::parse_event_t;
        if (depth > 6 || ++events > 160000) throw std::runtime_error("MDF2 JSON budget exceeded.");
        if (event == Event::object_start) keys.at(depth).clear();
        if (event == Event::key && !keys.at(depth - 1).insert(value.get<std::string>()).second)
            throw std::runtime_error("Duplicate MDF2 JSON field.");
        return true;
    });
}

void fields(const Json& item, std::size_t count)
{
    // All required keys are accessed with at(). An extra key cannot replace one.
    if (!item.is_object() || item.size() != count) throw std::runtime_error("Unexpected MDF2 fields.");
}

const Json& array(const Json& values, std::size_t limit)
{
    if (!values.is_array() || values.size() > limit) throw std::runtime_error("Invalid MDF2 array.");
    return values;
}

std::uint32_t word(const Json& value)
{
    if (!value.is_number_unsigned() || value.get<std::uint64_t>() > UINT32_MAX)
        throw std::runtime_error("Expected an unsigned 32-bit MDF2 field.");
    return value.get<std::uint32_t>();
}

float component(const Json& value)
{
    if (!value.is_number()) throw std::runtime_error("Expected a numeric MDF2 component.");
    const auto number = value.get<double>();
    if (!std::isfinite(number) || std::abs(number) > std::numeric_limits<float>::max())
        throw std::runtime_error("MDF2 component exceeds binary32 range.");
    const auto result = static_cast<float>(number);
    if (number != 0 && result == 0) throw std::runtime_error("MDF2 component underflow.");
    return result;
}

std::vector<render::LegacyMdfMaterial> materials(const Json& spec)
{
    fields(spec, 1);
    std::vector<render::LegacyMdfMaterial> result;
    for (const auto& row : array(spec.at("materials"), 255))
    {
        fields(row, 6);
        render::LegacyMdfMaterial m;
        m.name = row.at("name").get<std::string>();
        m.master_path = row.at("master_path").get<std::string>();
        m.shader_type = word(row.at("shader_type"));
        m.flags = word(row.at("flags"));
        for (const auto& t : array(row.at("textures"), 256))
        {
            fields(t, 2);
            m.textures.push_back({t.at("name").get<std::string>(), t.at("path").get<std::string>()});
        }
        for (const auto& p : array(row.at("properties"), 1024))
        {
            fields(p, 2);
            render::LegacyMdfProperty prop{p.at("name").get<std::string>(), {}};
            const bool bits = p.contains("component_bits");
            for (const auto& v : array(p.at(bits ? "component_bits" : "values"), 4))
                prop.values.push_back(bits ? std::bit_cast<float>(word(v)) : component(v));
            m.properties.push_back(std::move(prop));
        }
        result.push_back(std::move(m));
    }
    return result;
}
} // namespace

int handle_create_materials(const std::filesystem::path& destination, std::string_view profile,
                            std::span<const std::uint8_t> spec)
{
    const auto* route = resource::find_mdf2_route(profile);
    if (!route || !route->legacy_static() ||
        !destination.filename().string().ends_with(".mdf2." + std::to_string(route->suffix)))
        throw std::runtime_error("Expected re2-legacy or dmc5 with .mdf2.10, or re3-legacy with .mdf2.13.");
    const auto rows = materials(parse_spec(spec));
    const auto encoded = route->profile == resource::Mdf2Profile::Re3Legacy
        ? render::create_mdf13(rows, route->profile)
        : render::create_mdf10(rows, route->profile);
    publish_asset(destination, encoded, [&](auto bytes) {
        const auto reopened = render::read_mdf2_materials(bytes, route->suffix, route->profile);
        if (reopened.size() != rows.size()) throw std::runtime_error("MDF2 material count changed.");
    });
    std::cout << Json{{"profile", profile}, {"materials", rows.size()}, {"bytes", encoded.size()},
                      {"reopened", true}}.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
