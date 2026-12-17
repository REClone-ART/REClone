#include "reclone/rsz/schema/schema_registry.hpp"

#include <unordered_map>
#include <vector>

namespace reclone::rsz::schema
{

ParentSummary SchemaRegistry::inspect_parents() const
{
    // One outgoing edge per class. Walk each edge once, marking the
    // current path separately from earlier paths that end at a root
    // or an unresolved name. No recursion on user-supplied chains.
    enum class Visit { Active, Finished };
    std::unordered_map<const ClassDefinition*, Visit> state;
    std::vector<const ClassDefinition*> path;
    ParentSummary summary;

    for (const auto& entry : classes_by_id_)
    {
        const auto* node = &entry.second;
        while (node && !node->parent_name.empty())
        {
            const auto [it, inserted] = state.emplace(node, Visit::Active);
            if (!inserted)
            {
                if (it->second == Visit::Active)
                {
                    summary.has_cycle = true;
                }
                break;
            }

            path.push_back(node);
            ++summary.declared;
            const auto& parent = node->parent_name;
            node = find_by_name(parent);
            if (!node)
            {
                if (contains(parent))
                {
                    ++summary.ambiguous;
                }
                else
                {
                    ++summary.missing;
                }
            }
        }

        for (const auto* visited : path)
        {
            state.at(visited) = Visit::Finished;
        }
        path.clear();
    }
    return summary;
}

DeclaredRelation SchemaRegistry::declared_relation(
    std::uint32_t actual_id,
    std::uint32_t expected_id
) const
{
    const auto* node = find_by_id(actual_id);
    if (!node || !contains(expected_id))
    {
        return DeclaredRelation::Unresolved;
    }
    if (actual_id == expected_id)
    {
        return DeclaredRelation::Exact;
    }

    // Direct registration is also public. Bound the walk even for
    // a registry assembled by hand without the loader's cycle check.
    for (std::size_t i = 0; i < size(); ++i)
    {
        if (node->parent_name.empty())
        {
            return DeclaredRelation::NoDeclaredPath;
        }
        node = find_by_name(node->parent_name);
        if (!node)
        {
            return DeclaredRelation::Unresolved;
        }
        if (node->type_id == expected_id)
        {
            return DeclaredRelation::Derived;
        }
    }
    return DeclaredRelation::Cycle;
}

} // namespace reclone::rsz::schema
