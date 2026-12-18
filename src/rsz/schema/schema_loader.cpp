#include "reclone/rsz/schema/schema_loader.hpp"
#include "reclone/rsz/schema/field_type_resolver.hpp"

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
            static_cast<std::uint64_t>(
                signed_value
            );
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


std::uint32_t parse_crc(
    const Json& value
)
{
    if (value.is_string())
    {
        return parse_hex(
            value.get<std::string>()
        );
    }

    return read_unsigned(value, "crc");
}


// Decode one field definition without changing
// its original position inside the field array.
//
// Type interpretation is performed separately
// by FieldTypeResolver after metadata ingestion.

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


// Collect resolution statistics independently
// from the original field metadata.
//
// Every field belongs to exactly one resolution
// status category.

void record_field_resolution(
    const ClassDefinition& definition,
    std::size_t field_index,
    const FieldTypeResolution& resolution,
    SchemaLoadStatistics& statistics
)
{
    auto& counts = statistics.resolution;

    switch (resolution.status)
    {
        case FieldTypeResolutionStatus::
            ReportedOnly:
        {
            ++counts.reported_only_count;
            break;
        }

        case FieldTypeResolutionStatus::
            CandidateCorrection:
        {
            ++counts.candidate_correction_count;
            break;
        }

        case FieldTypeResolutionStatus::
            ConflictingMetadata:
        {
            ++counts.conflicting_metadata_count;
            break;
        }

        case FieldTypeResolutionStatus::
            OpaqueData:
        {
            ++counts.opaque_data_count;
            break;
        }

        case FieldTypeResolutionStatus::
            Unresolved:
        {
            ++counts.unresolved_count;
            break;
        }

        default:
        {
            throw SchemaError(
                SchemaLoadStatus::ParseError,
                "Invalid field resolution status."
            );
        }
    }

    // Opaque Data fields are counted without
    // creating a diagnostic for every occurrence.
    //
    // Reported-only fields require no additional
    // resolution diagnostic.

    if (
        resolution.status ==
            FieldTypeResolutionStatus::ReportedOnly ||
        resolution.status ==
            FieldTypeResolutionStatus::OpaqueData
    )
    {
        return;
    }

    FieldResolutionDiagnostic diagnostic;

    diagnostic.class_type_id =
        definition.type_id;

    diagnostic.field_index =
        field_index;

    diagnostic.resolution =
        resolution;

    statistics.resolution_diagnostics.push_back(
        std::move(diagnostic)
    );
}


// Decode one class and resolve its field metadata
// using the explicitly selected schema profile.

ClassDefinition parse_class(
    std::string_view identifier,
    const Json& value,
    const SchemaLoadOptions& options,
    const FieldTypeResolver& resolver,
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

    if (value.contains("parent"))
    {
        const auto& parent = value.at("parent");
        if (!parent.is_string() || parent.get_ref<const std::string&>().empty())
        {
            throw SchemaError(
                SchemaLoadStatus::InvalidSchema,
                "Invalid parent name for type " + std::string(identifier)
            );
        }
        definition.parent_name = parent.get<std::string>();
    }

    // Original RSZ metadata may contain unnamed
    // classes. Preserve numeric identifiers and
    // CRC values without inventing class names.
    //
    // Parent information is not guaranteed to
    // exist in the original RSZ dump.
    //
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
    std::unordered_map<std::string, std::size_t> first_ordinal;

    for (const auto& field_value : fields)
    {
        auto field =
            parse_field(field_value);

        const std::size_t field_index =
            definition.fields.size();

        if (!field.name.empty())
        {
            const auto [it, inserted] = first_ordinal.emplace(field.name, field_index);
            if (!inserted)
            {
                statistics.repeated_field_names.push_back(
                    {definition.type_id, it->second, field_index});
            }
        }

        // Resolve metadata without changing
        // original serialized type information.

        const auto resolution =
            resolver.resolve(field);

        // Preserve the reported field kind.
        //
        // A candidate interpretation must never
        // overwrite the original reported kind.

        field.kind =
            resolution.reported_kind;

        // Strict mode rejects unknown tokens,
        // not unverified semantic interpretations.

        if (!resolution.has_recognized_token())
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

        // Record interpretation results separately
        // from the original field definition.

        record_field_resolution(
            definition,
            field_index,
            resolution,
            statistics
        );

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

    // Reject unsupported profile identifiers.
    //
    // Selecting a supported profile does not
    // independently verify the input checksum.

    if (
        options.profile !=
            SchemaProfile::Unspecified &&
        !get_schema_profile_info(
            options.profile
        ).has_value()
    )
    {
        return failure(
            SchemaLoadStatus::InvalidInput,
            "Unsupported RSZ schema profile."
        );
    }

    if (options.format != SchemaFormat::ReRsz &&
        options.format != SchemaFormat::Reasy)
    {
        return failure(SchemaLoadStatus::InvalidInput, "Unsupported schema format.");
    }
    if (options.reasy_research && options.format != SchemaFormat::Reasy)
    {
        return failure(SchemaLoadStatus::InvalidInput, "Research mode requires REasy.");
    }
    if (options.format == SchemaFormat::Reasy &&
        options.profile != SchemaProfile::Unspecified)
    {
        return failure(
            SchemaLoadStatus::InvalidInput,
            "REasy requires the unspecified profile."
        );
    }

    try
    {
        // Validate duplicate keys using SAX events.
        //
        // Avoid callback-based DOM parsing because
        // repeated parent-object scans can become
        // expensive for large RSZ schemas.

        struct DuplicateKeyValidator final
            : nlohmann::json_sax<Json>
        {
            std::vector<
                std::unordered_set<std::string>
            > object_keys;

            bool null() override
            {
                return true;
            }

            bool boolean(bool) override
            {
                return true;
            }

            bool number_integer(
                number_integer_t
            ) override
            {
                return true;
            }

            bool number_unsigned(
                number_unsigned_t
            ) override
            {
                return true;
            }

            bool number_float(
                number_float_t,
                const string_t&
            ) override
            {
                return true;
            }

            bool string(
                string_t&
            ) override
            {
                return true;
            }

            bool binary(
                binary_t&
            ) override
            {
                return true;
            }

            bool start_object(
                std::size_t
            ) override
            {
                object_keys.emplace_back();

                return true;
            }

            bool key(
                string_t& value
            ) override
            {
                if (
                    !object_keys.empty() &&
                    !object_keys.back().insert(value).second
                )
                {
                    throw SchemaError(
                        object_keys.size() == 1 && value != "metadata"
                            ? SchemaLoadStatus::DuplicateTypeId
                            : SchemaLoadStatus::InvalidSchema,
                        "Duplicate JSON key: " + value
                    );
                }

                return true;
            }

            bool end_object() override
            {
                object_keys.pop_back();

                return true;
            }

            bool start_array(
                std::size_t
            ) override
            {
                return true;
            }

            bool end_array() override
            {
                return true;
            }

            bool parse_error(
                std::size_t,
                const std::string&,
                const Json::exception& error
            ) override
            {
                throw SchemaError(
                    error.id >= 100 && error.id < 200
                        ? SchemaLoadStatus::InvalidJson
                        : SchemaLoadStatus::InvalidSchema,
                    error.what()
                );
            }
        };

        // First pass:
        // Validate JSON syntax and duplicate keys
        // without constructing a JSON DOM.

        {
            DuplicateKeyValidator validator;

            const bool valid = Json::sax_parse(
                json_data.begin(),
                json_data.end(),
                &validator
            );

            if (!valid)
            {
                return failure(
                    SchemaLoadStatus::InvalidJson,
                    "RSZ schema JSON validation failed."
                );
            }
        }

        // Second pass:
        // Construct the JSON DOM without callbacks.

        const auto root = Json::parse(
            json_data.begin(),
            json_data.end()
        );

        if (!root.is_object())
        {
            return failure(
                SchemaLoadStatus::InvalidSchema,
                "RSZ schema root must be a JSON object."
            );
        }

        std::optional<ReasyMetadata> metadata;
        std::optional<std::string> comment;
        if (options.format == SchemaFormat::Reasy && root.contains("metadata"))
        {
            // Support the observed full-dump header. Never skip arbitrary
            // non-class keys or consume fields from a header as class data.
            const auto& header = root.at("metadata");
            if (!header.is_object() || !header.contains("fields") ||
                !header.at("fields").is_array() || !header.at("fields").empty())
            {
                return failure(SchemaLoadStatus::InvalidSchema, "Invalid REasy header fields.");
            }
            if (options.reasy_research && header.size() == 2 &&
                header.contains("comment") && header.at("comment").is_string() &&
                !header.at("comment").get_ref<const std::string&>().empty())
            {
                comment = header.at("comment").get<std::string>();
            }
            else if (header.contains("complete") && header.at("complete").is_boolean() &&
                     header.contains("resources_identified") &&
                     header.at("resources_identified").is_boolean())
            {
                metadata = ReasyMetadata{
                    header.at("complete").get<bool>(),
                    header.at("resources_identified").get<bool>()
                };
            }
            else
            {
                return failure(SchemaLoadStatus::InvalidSchema, "Unsupported REasy metadata header.");
            }
        }

        SchemaRegistry registry;

        SchemaLoadStatistics statistics;

        // A single resolver is used for the entire
        // schema ingestion operation.

        const FieldTypeResolver resolver(
            options.profile
        );

        for (
            auto iterator = root.begin();
            iterator != root.end();
            ++iterator
        )
        {
            if ((metadata || comment) && iterator.key() == "metadata")
            {
                continue;
            }

            auto definition = parse_class(
                iterator.key(),
                iterator.value(),
                options,
                resolver,
                statistics
            );

            const auto registration =
                registry.register_class(
                    std::move(definition),
                    true,
                    options.reasy_research ? NamePolicy::PreserveAmbiguous
                                           : NamePolicy::RequireUnique
                );

            switch (registration)
            {
                case RegistrationResult::Registered:
                {
                    ++statistics.class_count;
                    break;
                }

                case RegistrationResult::DuplicateTypeId:
                {
                    return failure(
                        SchemaLoadStatus::DuplicateTypeId,
                        "Duplicate RSZ type identifier: " +
                            iterator.key()
                    );
                }

                case RegistrationResult::DuplicateClassName:
                {
                    return failure(
                        SchemaLoadStatus::DuplicateClassName,
                        "Duplicate RSZ class name for type: " +
                            iterator.key()
                    );
                }

                case RegistrationResult::InvalidDefinition:
                {
                    return failure(
                        SchemaLoadStatus::InvalidSchema,
                        "Invalid RSZ class definition: " +
                            iterator.key()
                    );
                }
            }
        }

        statistics.parents = registry.inspect_parents();
        if (statistics.parents.has_cycle)
        {
            return failure(
                SchemaLoadStatus::InvalidSchema,
                "Cycle in declared RSZ parent links."
            );
        }

        // Every successfully imported field must
        // have exactly one resolution category.

        if (
            statistics.resolution.total_count() !=
            statistics.field_count
        )
        {
            return failure(
                SchemaLoadStatus::ParseError,
                "RSZ field resolution count mismatch."
            );
        }

        SchemaLoadResult result;

        result.status =
            SchemaLoadStatus::Success;

        result.registry.emplace(
            std::move(registry)
        );

        result.statistics =
            std::move(statistics);

        result.profile = options.profile;
        result.format = options.format;
        result.reasy_metadata = metadata;
        result.reasy_comment = std::move(comment);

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

        const auto remaining =
            stream.gcount();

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

        return load(
            content,
            options
        );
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
