
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "reclone/rsz/schema/class_definition.hpp"

namespace reclone::rsz::schema
{

// Describes the result of registering a class definition.
enum class RegistrationResult
{
    Registered,
    InvalidDefinition,
    DuplicateTypeId,
    DuplicateClassName
};

// Stores and provides access to game-specific RSZ class definitions.
//
// A registry can represent the schema metadata for a particular
// game and version.
class SchemaRegistry
{
public:

    // Registers a class definition.
    //
    // Type IDs and class names must be unique within this registry.
    RegistrationResult register_class(ClassDefinition definition)
    {
        if (definition.name.empty())
        {
            return RegistrationResult::InvalidDefinition;
        }

        if (classes_by_id_.find(definition.type_id) != classes_by_id_.end())
        {
            return RegistrationResult::DuplicateTypeId;
        }

        if (type_ids_by_name_.find(definition.name) != type_ids_by_name_.end())
        {
            return RegistrationResult::DuplicateClassName;
        }

        const std::uint32_t type_id = definition.type_id;
        const std::string class_name = definition.name;

        classes_by_id_.emplace(type_id, std::move(definition));
        type_ids_by_name_.emplace(class_name, type_id);

        return RegistrationResult::Registered;
    }

    // Finds a class using its numeric type ID.
    //
    // Returns nullptr if the class is not registered.
    [[nodiscard]]
    const ClassDefinition* find_by_id(std::uint32_t type_id) const
    {
        const auto it = classes_by_id_.find(type_id);

        if (it == classes_by_id_.end())
        {
            return nullptr;
        }

        return &it->second;
    }

    // Finds a class using its fully qualified name.
    //
    // Returns nullptr if the class is not registered.
    [[nodiscard]]
    const ClassDefinition* find_by_name(std::string_view name) const
    {
        const auto it = type_ids_by_name_.find(std::string(name));

        if (it == type_ids_by_name_.end())
        {
            return nullptr;
        }

        return find_by_id(it->second);
    }

    // Checks whether a class is registered.
    [[nodiscard]]
    bool contains(std::uint32_t type_id) const
    {
        return classes_by_id_.find(type_id) != classes_by_id_.end();
    }

    // Checks whether a class name is registered.
    [[nodiscard]]
    bool contains(std::string_view name) const
    {
        return type_ids_by_name_.find(std::string(name))
            != type_ids_by_name_.end();
    }

    // Checks whether a stored CRC matches the registered class CRC.
    [[nodiscard]]
    bool crc_matches(
        std::uint32_t type_id,
        std::uint32_t stored_crc
    ) const
    {
        const ClassDefinition* definition = find_by_id(type_id);

        return definition != nullptr
            && definition->crc == stored_crc;
    }

    // Returns the number of registered classes.
    [[nodiscard]]
    std::size_t size() const noexcept
    {
        return classes_by_id_.size();
    }

    // Checks whether the registry contains no classes.
    [[nodiscard]]
    bool empty() const noexcept
    {
        return classes_by_id_.empty();
    }

    // Removes all registered class definitions.
    void clear() noexcept
    {
        classes_by_id_.clear();
        type_ids_by_name_.clear();
    }

private:

    // Primary lookup: numeric type ID -> class definition.
    std::unordered_map<std::uint32_t, ClassDefinition> classes_by_id_;

    // Secondary lookup: class name -> numeric type ID.
    std::unordered_map<std::string, std::uint32_t> type_ids_by_name_;
};

} // namespace reclone::rsz::schema
