#include "reclone/scene/scene_metadata.hpp"

#include <stdexcept>

int main()
{
    using reclone::scene::SceneMetadata;
    const auto metadata = SceneMetadata::parse("A",
        R"({"A":{"one":"Label","two":null},"B":{"one":"fallback"}})",
        R"({"Owner":[{"fields":["label","fallback"],"value":true}]})",
        R"({"A":{"base":{"x":1,"nested":{"a":1}},"derived":{"like":"base","nested":{"b":2}}}})");
    reclone::rsz::schema::ClassDefinition owner;
    owner.name = "Owner";
    owner.fields.resize(2);
    owner.fields[0].name = "fallback";
    owner.fields[1].name = "label";
    const auto& hint = metadata.defaults().at("Owner").front();
    if (metadata.role_ordinal(owner, "one") != 1 || metadata.role_ordinal(owner, "two") ||
        metadata.role_ordinal(owner, "missing") || metadata.default_ordinal(owner, hint) != 1 ||
        metadata.spawners().at("derived") != R"({"like":"base","nested":{"b":2},"x":1})")
    {
        throw std::runtime_error("Scope, alias priority or shallow prefab inheritance changed.");
    }
    owner.fields.push_back(owner.fields[1]);
    if (metadata.role_ordinal(owner, "one") || metadata.default_ordinal(owner, hint))
    {
        throw std::runtime_error("An ambiguous label resolved to a single field.");
    }
    return 0;
}
