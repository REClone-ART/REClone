#include "reclone/scene/scene_metadata.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <stdexcept>

namespace reclone::scene
{
namespace
{
using Json = nlohmann::json;

char lower_ascii(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}

SuggestedValue suggestion(const Json& value)
{
    if (value.is_boolean())
    {
        return value.get<bool>();
    }
    if (value.is_number())
    {
        return value.get<double>();
    }
    return value.get<std::vector<double>>();
}
} // namespace

SceneMetadata SceneMetadata::parse(const std::string& game, std::string_view fields,
                                   std::string_view defaults, std::string_view spawners)
{
    SceneMetadata result;
    const auto tables = Json::parse(fields);
    const auto entries = Json::parse(defaults);
    const auto rules = Json::parse(spawners).value(game, Json::object());
    for (const auto& [role, label] : tables.at(game).items())
    {
        auto& value = result.labels_[role];
        if (!label.is_null())
        {
            value = label.get<std::string>();
        }
    }
    for (const auto& [owner, hints] : entries.items())
    {
        for (const auto& entry : hints)
        {
            result.defaults_[owner].push_back({
                entry.at("fields").get<std::vector<std::string>>(), suggestion(entry.at("value"))
            });
        }
    }
    // REasy spawn_rules.spawners uses a single, shallow dictionary union.
    // Read the original base record even if it has its own "like" entry.
    for (const auto& [name, rule] : rules.items())
    {
        Json merged = Json::object();
        if (rule.contains("like"))
        {
            merged = rules.at(rule.at("like").get<std::string>());
        }
        merged.update(rule);
        result.spawners_[name] = merged.dump();
    }
    return result;
}

std::optional<std::size_t> SceneMetadata::role_ordinal(
    const rsz::schema::ClassDefinition& owner, const std::string& role) const
{
    const auto label = labels_.find(role);
    if (label == labels_.end() || !label->second)
    {
        return std::nullopt;
    }
    std::optional<std::size_t> found;
    for (std::size_t i = 0; i < owner.fields.size(); ++i)
    {
        if (std::ranges::equal(owner.fields[i].name, *label->second, {}, lower_ascii, lower_ascii))
        {
            if (found)
            {
                return std::nullopt;
            }
            found = i;
        }
    }
    return found;
}

std::optional<std::size_t> SceneMetadata::default_ordinal(
    const rsz::schema::ClassDefinition& owner, const DefaultHint& hint)
{
    // Preserve REasy's alias priority. A repeated label has no safe ordinal.
    for (const auto& alias : hint.aliases)
    {
        std::optional<std::size_t> found;
        for (std::size_t i = 0; i < owner.fields.size(); ++i)
        {
            if (owner.fields[i].name == alias)
            {
                if (found)
                {
                    return std::nullopt;
                }
                found = i;
            }
        }
        if (found)
        {
            return found;
        }
    }
    return std::nullopt;
}
} // namespace reclone::scene
