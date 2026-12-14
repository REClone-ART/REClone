#include "reclone/rsz/schema/schema_loader.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace reclone::rsz::schema
{

namespace
{

using Json = nlohmann::json;

class SchemaError : public std::runtime_error
{
public:
    SchemaError(
        SchemaLoadStatus status,
        const std::string& message
    )
        : std::runtime_error(message),
          status_(status)
    {
    }

    [[nodiscard]]
    SchemaLoadStatus status() const noexcept
    {
        return status_;
    }

private:
    SchemaLoadStatus status_;
};

SchemaLoadResult failure(
    SchemaLoadStatus status,
    std::string message
)
{
    SchemaLoadResult result;

    result.status = status;
    result.error_message = std::move(message);

    return result;
}

// Parse hexadecimal identifiers without relying
// on locale-dependent numeric conversion.

std::uint32_t parse_hex(
    std::string_view text
)
{
    if (
        text.starts_with("0x") ||
        text.starts_with("0X")
    )
    {
        text.remove_prefix(2);
    }

    if (text.empty())
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "Empty hexadecimal identifier."
        );
    }

    std::uint32_t value = 0;

    const auto* begin = text.data();
    const auto* end = begin + text.size();

    const auto result = std::from_chars(
        begin,
        end,
        value,
        16
    );

    if (
        result.ec != std::errc{} ||
        result.ptr != end
    )
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "Invalid hexadecimal identifier: " +
                std::string(text)
        );
    }

    return value;
}

// Read nonnegative integers without silently
// truncating or wrapping out-of-range values.

std::uint32_t read_unsigned(
    const Json& value,
    std::string_view field_name
)
{
    std::uint64_t number = 0;

    if (value.is_number_unsigned())
    {
        number = value.get<std::uint64_t>();
    }
    else if (value.is_number_integer())
    {
        const auto signed_value =
            value.get<std::int64_t>();

        if (signed_value < 0)
        {
            throw SchemaError(
                SchemaLoadStatus::InvalidSchema,
                "Negative value in field: " +
                    std::string(field_name)
            );
        }

        number =
            static_cast<std::uint64_t>(signed_value);
    }
    else
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "Expected integer in field: " +
                std::string(field_name)
        );
    }

    if (
        number >
        std::numeric_limits<std::uint32_t>::max()
    )
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "Integer exceeds 32-bit range: " +
                std::string(field_name)
        );
    }

    return static_cast<std::uint32_t>(number);
}

std::uint32_t parse_crc(const Json& value)
{
    if (value.is_string())
    {
        return parse_hex(
            value.get<std::string>()
        );
    }

    return read_unsigned(value, "crc");
}

// Map recognized serialized field tokens to
// REClone's independent field kind representation.
//
// Unknown tokens remain preserved in the
// original FieldDefinition metadata.

FieldKind parse_field_kind(
    std::string_view type
)
{
    static const std::unordered_map<
        std::string_view,
        FieldKind
    > kinds{
        {"Bool", FieldKind::Boolean},
        {"Boolean", FieldKind::Boolean},

        {"S8", FieldKind::S8},
        {"S16", FieldKind::S16},
        {"S32", FieldKind::S32},
        {"S64", FieldKind::S64},

        {"U8", FieldKind::U8},
        {"U16", FieldKind::U16},
        {"U32", FieldKind::U32},
        {"U64", FieldKind::U64},

        {"F16", FieldKind::F16},
        {"F32", FieldKind::F32},
        {"F64", FieldKind::F64},

        {"String", FieldKind::String},
        {"Guid", FieldKind::Guid},

        {"Object", FieldKind::ObjectReference},
        {"UserData", FieldKind::UserData},
        {"GameObjectRef", FieldKind::GameObjectReference},
        {"Resource", FieldKind::Resource},
        {"Uri", FieldKind::Uri},

        {"Float2", FieldKind::Float2},
        {"Float3", FieldKind::Float3},
        {"Float4", FieldKind::Float4},

        {"Int2", FieldKind::Int2},
        {"Int3", FieldKind::Int3},
        {"Int4", FieldKind::Int4},

        {"Uint2", FieldKind::Uint2},
        {"Uint3", FieldKind::Uint3},

        {"Vec2", FieldKind::Vec2},
        {"Vec3", FieldKind::Vec3},
        {"Vec4", FieldKind::Vec4},

        {"Half4", FieldKind::Half4},
        {"Mat4", FieldKind::Mat4},
        {"Quaternion", FieldKind::Quaternion},

        {"AABB", FieldKind::Aabb},
        {"Aabb", FieldKind::Aabb},

        {"Capsule", FieldKind::Capsule},
        {"Color", FieldKind::Color},
        {"Cylinder", FieldKind::Cylinder},
        {"Frustum", FieldKind::Frustum},
        {"KeyFrame", FieldKind::KeyFrame},

        {"OBB", FieldKind::Obb},
        {"Obb", FieldKind::Obb},

        {"Plane", FieldKind::Plane},
        {"Point", FieldKind::Point},
        {"Position", FieldKind::Position},
        {"Range", FieldKind::Range},
        {"RangeI", FieldKind::RangeI},
        {"Rect", FieldKind::Rect},
        {"RuntimeType", FieldKind::RuntimeType},
        {"Size", FieldKind::Size},
        {"Sphere", FieldKind::Sphere},
        {"Struct", FieldKind::Struct},
        {"Triangle", FieldKind::Triangle},

        {"Data", FieldKind::Data},
        {"DateTime", FieldKind::DateTime},
        {"C8", FieldKind::C8}
    };

    const auto iterator = kinds.find(type);

    if (iterator == kinds.end())
    {
        return FieldKind::Unknown;
    }

    return iterator->second;
}

// Decode one field definition without changing
// its original position inside the field array.

FieldDefinition parse_field(
    const Json& value
)
{
    if (!value.is_object())
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "RSZ field definition must be an object."
        );
    }

    FieldDefinition field;

    field.name =
        value.at("name").get<std::string>();

    field.type_name =
        value.at("type").get<std::string>();

    field.original_type_name =
        value.value(
            "original_type",
            std::string{}
        );

    field.kind =
        parse_field_kind(field.type_name);

    field.alignment =
        read_unsigned(
            value.at("align"),
            "align"
        );

    field.size =
        read_unsigned(
            value.at("size"),
            "size"
        );

    field.is_array =
        value.value("array", false);

    field.is_native =
        value.value("native", false);

    if (field.type_name.empty())
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "RSZ field contains an empty type token."
        );
    }

    return field;
}

// Preserve detailed metadata for an unknown field.
//
// Do not infer its binary representation from
// size, alignment or original type name alone.

void record_unknown_field(
    const ClassDefinition& definition,
    const FieldDefinition& field,
    std::size_t field_index,
    SchemaLoadStatistics& statistics
)
{
    UnknownFieldDiagnostic diagnostic;

    diagnostic.class_type_id =
        definition.type_id;

    diagnostic.class_name =
        definition.name;

    diagnostic.field_index =
        field_index;

    diagnostic.field_name =
        field.name;

    diagnostic.type_name =
        field.type_name;

    diagnostic.original_type_name =
        field.original_type_name;

    diagnostic.size =
        field.size;

    diagnostic.alignment =
        field.alignment;

    diagnostic.is_array =
        field.is_array;

    diagnostic.is_native =
        field.is_native;

    statistics.unknown_fields.push_back(
        std::move(diagnostic)
    );

    ++statistics.unknown_field_count;
}

ClassDefinition parse_class(
    std::string_view identifier,
    const Json& value,
    const SchemaLoadOptions& options,
    SchemaLoadStatistics& statistics
)
{
    if (!value.is_object())
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "RSZ class definition must be an object."
        );
    }

    ClassDefinition definition;

    definition.type_id =
        parse_hex(identifier);

    definition.crc =
        parse_crc(value.at("crc"));

    definition.name =
        value.at("name").get<std::string>();

    definition.is_native =
        value.value("native", false);

    // Original RSZ metadata may contain unnamed
    // classes. Preserve numeric identifiers and
    // CRC values without inventing class names.

    // Parent information is not guaranteed to
    // exist in the original RSZ dump.
    // Do not infer inheritance from class names.

    const auto& fields = value.at("fields");

    if (!fields.is_array())
    {
        throw SchemaError(
            SchemaLoadStatus::InvalidSchema,
            "Invalid field array in class: " +
                definition.name
        );
    }

    definition.fields.reserve(fields.size());

    for (const auto& field_value : fields)
    {
        auto field = parse_field(field_value);

        const std::size_t field_index =
            definition.fields.size();

        if (field.kind == FieldKind::Unknown)
        {
            if (options.reject_unknown_field_types)
            {
                throw SchemaError(
                    SchemaLoadStatus::InvalidSchema,
                    "Unsupported RSZ field type: " +
                        field.type_name
                );
            }

            record_unknown_field(
                definition,
                field,
                field_index,
                statistics
            );
        }

        definition.fields.push_back(
            std::move(field)
        );

        ++statistics.field_count;
    }

    return definition;
}

} // namespace

SchemaLoadResult SchemaLoader::load(
    std::string_view json_data,
    const SchemaLoadOptions& options
) const
{
    if (json_data.empty())
    {
        return failure(
            SchemaLoadStatus::InvalidInput,
            "RSZ schema input is empty."
        );
    }

    try
    {
        // Detect duplicate JSON keys before
        // the JSON library can replace them.

        std::vector<
            std::unordered_set<std::string>
        > object_keys;

        const auto callback =
            [&object_keys](
                int,
                Json::parse_event_t event,
                Json& parsed
            )
        {
            if (
                event ==
                Json::parse_event_t::object_start
            )
            {
                object_keys.emplace_back();
            }
            else if (
                event ==
                Json::parse_event_t::key
            )
            {
                const auto key =
                    parsed.get<std::string>();

                if (
                    !object_keys.empty() &&
                    !object_keys.back().insert(key).second
                )
                {
                    throw SchemaError(
                        object_keys.size() == 1
                            ? SchemaLoadStatus::DuplicateTypeId
                            : SchemaLoadStatus::InvalidSchema,
                        "Duplicate JSON key: " + key
                    );
                }
            }
            else if (
                event ==
                Json::parse_event_t::object_end
            )
            {
                object_keys.pop_back();
            }

            return true;
        };

        const auto root = Json::parse(
            json_data.begin(),
            json_data.end(),
            callback
        );

        if (!root.is_object())
        {
            return failure(
                SchemaLoadStatus::InvalidSchema,
                "RSZ schema root must be a JSON object."
            );
        }

        SchemaRegistry registry;
        SchemaLoadStatistics statistics;

        for (
            auto iterator = root.begin();
            iterator != root.end();
            ++iterator
        )
        {
            auto definition = parse_class(
                iterator.key(),
                iterator.value(),
                options,
                statistics
            );

            const auto registration =
                registry.register_class(
                    std::move(definition),
                    true
                );

            switch (registration)
            {
                case RegistrationResult::Registered:
                    ++statistics.class_count;
                    break;

                case RegistrationResult::DuplicateTypeId:
                    return failure(
                        SchemaLoadStatus::DuplicateTypeId,
                        "Duplicate RSZ type identifier: " +
                            iterator.key()
                    );

                case RegistrationResult::DuplicateClassName:
                    return failure(
                        SchemaLoadStatus::DuplicateClassName,
                        "Duplicate RSZ class name for type: " +
                            iterator.key()
                    );

                case RegistrationResult::InvalidDefinition:
                    return failure(
                        SchemaLoadStatus::InvalidSchema,
                        "Invalid RSZ class definition: " +
                            iterator.key()
                    );
            }
        }

        SchemaLoadResult result;

        result.status = SchemaLoadStatus::Success;

        result.registry.emplace(
            std::move(registry)
        );

        result.statistics =
            std::move(statistics);

        return result;
    }
    catch (const SchemaError& error)
    {
        return failure(
            error.status(),
            error.what()
        );
    }
    catch (const Json::parse_error& error)
    {
        return failure(
            SchemaLoadStatus::InvalidJson,
            error.what()
        );
    }
    catch (const Json::exception& error)
    {
        return failure(
            SchemaLoadStatus::InvalidSchema,
            error.what()
        );
    }
    catch (const std::exception& error)
    {
        return failure(
            SchemaLoadStatus::ParseError,
            error.what()
        );
    }
}

SchemaLoadResult SchemaLoader::load_file(
    const std::filesystem::path& path,
    const SchemaLoadOptions& options
) const
{
    if (path.empty())
    {
        return failure(
            SchemaLoadStatus::InvalidInput,
            "RSZ schema file path is empty."
        );
    }

    try
    {
        std::ifstream stream(
            path,
            std::ios::binary
        );

        if (!stream.is_open())
        {
            return failure(
                SchemaLoadStatus::FileOpenError,
                "Unable to open RSZ schema file."
            );
        }

        std::string content;

        std::array<char, 65536> buffer{};

        // Read in bounded chunks without relying
        // on unchecked file-size conversions.

        while (stream.read(
            buffer.data(),
            static_cast<std::streamsize>(
                buffer.size()
            )
        ))
        {
            content.append(
                buffer.data(),
                buffer.size()
            );
        }

        const auto remaining = stream.gcount();

        if (remaining > 0)
        {
            content.append(
                buffer.data(),
                static_cast<std::size_t>(
                    remaining
                )
            );
        }

        if (stream.bad() || !stream.eof())
        {
            return failure(
                SchemaLoadStatus::FileReadError,
                "Unable to read complete RSZ schema file."
            );
        }

        return load(content, options);
    }
    catch (const std::exception& error)
    {
        return failure(
            SchemaLoadStatus::FileReadError,
            error.what()
        );
    }
}

} // namespace reclone::rsz::schema
