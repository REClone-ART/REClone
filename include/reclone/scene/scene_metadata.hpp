#pragma once

#include "reclone/rsz/schema/class_definition.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace reclone::scene
{
// A suggestion for a newly created instance. Never substitute for serialized data.
using SuggestedValue = std::variant<bool, double, std::vector<double>>;

struct DefaultHint
{
    std::vector<std::string> aliases;
    SuggestedValue value;
};

// Scene field labels are game-specific. Callers must select the owning class
// from the same game's registry. A role alone cannot identify its owner.
class SceneMetadata
{
public:
    using Labels = std::map<std::string, std::optional<std::string>>;
    using Rules = std::map<std::string, std::string>;

    static SceneMetadata parse(const std::string& game, std::string_view fields,
                               std::string_view defaults, std::string_view spawners);

    [[nodiscard]] const Labels& labels() const { return labels_; }
    [[nodiscard]] const std::map<std::string, std::vector<DefaultHint>>& defaults() const
    {
        return defaults_;
    }
    // Resolved, game-local JSON records. Paths in these records are inert.
    [[nodiscard]] const Rules& spawners() const { return spawners_; }

    [[nodiscard]] std::optional<std::size_t> role_ordinal(
        const rsz::schema::ClassDefinition& owner, const std::string& role) const;

    [[nodiscard]] static std::optional<std::size_t> default_ordinal(
        const rsz::schema::ClassDefinition& owner, const DefaultHint& hint);

private:
    Labels labels_;
    std::map<std::string, std::vector<DefaultHint>> defaults_;
    Rules spawners_;
};
} // namespace reclone::scene
