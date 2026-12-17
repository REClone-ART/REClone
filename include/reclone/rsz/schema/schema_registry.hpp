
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

enum class RegistrationResult
{
    Registered,
    InvalidDefinition,
    DuplicateTypeId,
    DuplicateClassName
};

// These results describe recorded metadata only. A missing path
// cannot rule out a runtime interface or an omitted declaration.
enum class DeclaredRelation
{
    Exact,
    Derived,
    NoDeclaredPath,
    Unresolved,
    Cycle
};

struct ParentSummary
{
    std::size_t declared = 0;
    std::size_t missing = 0;
    bool has_cycle = false;
};

class SchemaRegistry
{
public:

    // Register a class definition.
    //
    // Type identifiers must always be unique.
    // Nonempty class names must also be unique.
    //
    // Unnamed classes are permitted only when
    // explicitly requested by the caller.

    RegistrationResult register_class(
        ClassDefinition definition,
        bool allow_unnamed = false
    )
    {
        if (definition.name.empty() && !allow_unnamed)
        {
            return RegistrationResult::InvalidDefinition;
        }

        if (classes_by_id_.find(definition.type_id) !=
            classes_by_id_.end())
        {
            return RegistrationResult::DuplicateTypeId;
        }

        if (
            !definition.name.empty() &&
            type_ids_by_name_.find(definition.name) !=
                type_ids_by_name_.end()
        )
        {
            return RegistrationResult::DuplicateClassName;
        }

        const std::uint32_t type_id = definition.type_id;
        const std::string class_name = definition.name;

        classes_by_id_.emplace(
            type_id,
            std::move(definition)
        );

        // Unnamed definitions remain accessible by
        // their original numeric type identifier.

        if (!class_name.empty())
        {
            try
            {
                type_ids_by_name_.emplace(
                    class_name,
                    type_id
                );
            }
            catch (...)
            {
                classes_by_id_.erase(type_id);
                throw;
            }
        }

        return RegistrationResult::Registered;
    }

    [[nodiscard]]
    const ClassDefinition* find_by_id(
        std::uint32_t type_id
    ) const
    {
        const auto it =
            classes_by_id_.find(type_id);

        if (it == classes_by_id_.end())
        {
            return nullptr;
        }

        return &it->second;
    }

    [[nodiscard]]
    const ClassDefinition* find_by_name(
        std::string_view name
    ) const
    {
        if (name.empty())
        {
            return nullptr;
        }

        const auto it =
            type_ids_by_name_.find(std::string(name));

        if (it == type_ids_by_name_.end())
        {
            return nullptr;
        }

        return find_by_id(it->second);
    }

    [[nodiscard]]
    bool contains(std::uint32_t type_id) const
    {
        return classes_by_id_.find(type_id)
            != classes_by_id_.end();
    }

    [[nodiscard]]
    bool contains(std::string_view name) const
    {
        if (name.empty())
        {
            return false;
        }

        return type_ids_by_name_.find(std::string(name))
            != type_ids_by_name_.end();
    }

    [[nodiscard]]
    bool crc_matches(
        std::uint32_t type_id,
        std::uint32_t stored_crc
    ) const
    {
        const ClassDefinition* definition =
            find_by_id(type_id);

        return definition != nullptr
            && definition->crc == stored_crc;
    }

    [[nodiscard]]
    std::size_t size() const noexcept
    {
        return classes_by_id_.size();
    }

    [[nodiscard]]
    bool empty() const noexcept
    {
        return classes_by_id_.empty();
    }

    // Resolve against this registry only, after registering all classes.
    [[nodiscard]]
    ParentSummary inspect_parents() const;

    [[nodiscard]]
    DeclaredRelation declared_relation(
        std::uint32_t actual_id,
        std::uint32_t expected_id
    ) const;

    void clear() noexcept
    {
        classes_by_id_.clear();
        type_ids_by_name_.clear();
    }

private:

    // All registered definitions, including
    // unnamed classes.

    std::unordered_map<
        std::uint32_t,
        ClassDefinition
    > classes_by_id_;

    // Secondary index for named definitions only.

    std::unordered_map<
        std::string,
        std::uint32_t
    > type_ids_by_name_;
};

} // namespace reclone::rsz::schema
