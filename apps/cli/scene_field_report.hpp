#pragma once

#include "reclone/scene/re3_scene_fields.hpp"
#include <nlohmann/json_fwd.hpp>

namespace reclone::cli
{
// Populate an existing structural report or replace it with a diagnostic.
void add_scene_fields(nlohmann::json& report, const scene::Re3Scene& scene,
                      const rsz::schema::SchemaRegistry& registry, bool fields, bool graph);
} // namespace reclone::cli
