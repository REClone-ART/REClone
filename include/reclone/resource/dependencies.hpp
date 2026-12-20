#pragma once

#include "reclone/resource/catalog.hpp"
#include "reclone/resource/legacy_directories.hpp"

#include <map>

namespace reclone::resource
{
struct Dependency
{
    std::size_t source;
    std::string table;
    std::uint32_t ordinal;
    std::size_t record_offset;
    std::optional<std::size_t> string_offset;
    std::optional<std::uint32_t> instance;
    std::u16string original;
    std::string path; // ASCII only. Preserve other code units without guessing a key.
    Match target;
    std::string traversal;
};

struct DependencyGraph
{
    std::vector<std::size_t> users;
    std::vector<Dependency> edges;
    std::size_t decoded_bytes = 0;
    std::size_t unresolved = 0;
};

// Follows only unambiguous RE3 USER.2 table paths. Other resources are
// leaves. This does not discover references hidden in instance fields.
[[nodiscard]] DependencyGraph trace_user_dependencies(Catalog& catalog, std::string_view root);

// Ordered bank rows may share the same catalog entry. Resolve UVAR/JMAP
// as leaves and retain each selected MOTLIST directory once by entry ID.
struct MotionBankDependencies
{
    MotionDirectory bank;
    Match uvar, jmap;
    std::vector<Match> targets; // Same order as bank.list_paths.
    std::map<std::size_t, MotionDirectory> lists;
    std::size_t decoded_bytes = 0;
    std::size_t unresolved = 0;
};

[[nodiscard]] MotionBankDependencies load_re3_motion_bank(Catalog& catalog, std::string_view root);
} // namespace reclone::resource
