#pragma once

#include "reclone/scene/re3_scene_reader.hpp"
#include "reclone/rsz/schema/schema_registry.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace reclone::scene
{
// Exact bytes, including any padding before the span, remain in rsz.data.
// String spans include the count. Array count spans cover the count only.
struct FieldSpan
{
    std::size_t offset;
    std::size_t size;
    std::size_t gap;
};

struct InstanceReference
{
    std::uint32_t index; // Zero is null. A name match alone never authorizes a read.
    rsz::schema::DeclaredRelation relation;
};

using Identifier = std::array<std::uint8_t, 16>;
// monostate is a known fixed extent with no verified semantic interpretation.
using SceneValue = std::variant<std::monostate, bool, std::int64_t, std::uint64_t,
                                float, double, std::string, Identifier, InstanceReference,
                                std::vector<float>, std::vector<std::int32_t>,
                                std::vector<std::uint32_t>>;

struct FieldValue
{
    FieldSpan span;
    SceneValue value;
};

struct DecodedField
{
    std::optional<FieldSpan> count;
    std::vector<FieldValue> values; // One scalar, or the elements in file order.
};

struct InstanceFields
{
    std::optional<std::size_t> external_row;
    std::vector<DecodedField> fields; // Indexed by schema ordinal, never by label.
};

struct SceneFieldTrace
{
    std::vector<InstanceFields> instances;
    std::size_t consumed_bytes = 0;
    std::size_t gap_bytes = 0;
    std::size_t field_count = 0;
    std::size_t value_count = 0;
    std::size_t opaque_count = 0;
};

struct FieldError
{
    std::string code;
    std::string message;
    std::size_t payload_offset;
    std::optional<std::size_t> instance;
    std::optional<std::size_t> ordinal;
    std::optional<std::size_t> element;
};

// Supply a successful structural read and the authenticated RE3 non-RT
// registry. A failure returns a diagnostic instead of a partial trace.
using SceneFieldResult = std::variant<SceneFieldTrace, FieldError>;
[[nodiscard]] SceneFieldResult decode_re3_fields(
    const Re3Scene& scene, const rsz::schema::SchemaRegistry& registry);
} // namespace reclone::scene
