
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "reclone/rsz/schema/class_definition.hpp"

namespace reclone::rsz::schema
{

enum class NamePolicy { RequireUnique, PreserveAmbiguous };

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
    std::size_t ambiguous = 0;
};

class SchemaRegistry
{
public:

    // Register a class definition.
    //
    // Type identifiers must always be unique.
    // Nonempty names must be unique unless explicitly preserved for research.
    //
    // Unnamed classes are permitted only when
    // explicitly requested by the caller.

    RegistrationResult register_class(
        ClassDefinition definition,
        bool allow_unnamed = false,
        NamePolicy names = NamePolicy::RequireUnique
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
            names == NamePolicy::RequireUnique &&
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
                const auto [it, inserted] =
                    type_ids_by_name_.try_emplace(class_name, type_id);
                if (!inserted && it->second)
                {
                    // Retain every definition by ID, but never prefer the
                    // first or last declaration of a shared name.
                    it->second.reset();
                    ++ambiguous_names_;
                }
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

        if (it == type_ids_by_name_.end() || !it->second)
        {
            return nullptr;
        }

        return find_by_id(*it->second);
    }

    [[nodiscard]]
    std::size_t ambiguous_name_count() const noexcept
    {
        return ambiguous_names_;
    }

    [[nodiscard]]
    bool contains(std::uint32_t type_id) const
    {
        return classes_by_id_.find(type_id)
            != classes_by_id_.end();
    }

    // Includes ambiguous names. Only find_by_name establishes uniqueness.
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
        ambiguous_names_ = 0;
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
        std::optional<std::uint32_t>
    > type_ids_by_name_;
    std::size_t ambiguous_names_ = 0;
};

} // namespace reclone::rsz::schema
