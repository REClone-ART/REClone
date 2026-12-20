#pragma once

#include "reclone/render/tex_document.hpp"
#include <nlohmann/json_fwd.hpp>

namespace reclone::cli
{
nlohmann::json tex_summary(const render::TexDocument& doc);
void add_slice_digest(nlohmann::json& summary, const render::TexPixels& image);
} // namespace reclone::cli
