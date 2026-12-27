#pragma once

#include "reclone/render/mdf2.hpp"

namespace reclone::render::mdf2_detail
{
// Called only after the common reader has bounded every row, label and
// value block. Validate the packed writer's ordering and consume its tail.
void inspect_reasy(std::span<const std::byte> bytes, Mdf2Inspection& file);
} // namespace reclone::render::mdf2_detail
