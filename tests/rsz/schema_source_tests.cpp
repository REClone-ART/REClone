#include "reclone/rsz/schema/schema_loader.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace
{
using namespace reclone::rsz::schema;
using Relation = DeclaredRelation;

void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

constexpr std::string_view full = R"({
    "metadata":{"complete":false,"resources_identified":true,"fields":[]},
    "0":{"name":"","crc":"0","fields":[]},
    "1":{"name":"Child","parent":"Middle","crc":"10","fields":[]},
    "2":{"name":"Other","parent":"Middle","crc":"20","fields":[]},
    "3":{"name":"Middle","parent":"Base","crc":"30","fields":[]},
    "4":{"name":"Base","crc":"40","fields":[]},
    "5":{"name":"Dangling","parent":"base","crc":"50","fields":[]},
    "6":{"name":"Leaf","parent":"Dangling","crc":"60","fields":[]}
})";

SchemaLoadOptions reasy()
{
    SchemaLoadOptions options;
    options.format = SchemaFormat::Reasy;
    return options;
}

void test_isolated_sources()
{
    const SchemaLoader loader;
    require(!loader.load(full).succeeded(), "Default format must reject header");
    const auto a = loader.load(full, reasy());
    require(a.succeeded() && a.format == SchemaFormat::Reasy, "Load REasy");
    require(a.reasy_metadata && !a.reasy_metadata->complete &&
            a.reasy_metadata->resources_identified, "Keep producer flags");
    require(a.statistics.class_count == 7 && a.registry->contains(0) &&
            a.statistics.field_count == 0, "Count zero ID and exclude metadata");
    require(a.statistics.parents.declared == 5 && a.statistics.parents.missing == 1,
            "Count shared edges and missing direct targets once");
    const auto& r = *a.registry;
    require(r.find_by_id(5) && r.find_by_id(5)->parent_name == "base",
            "Keep exact missing name");
    require(r.declared_relation(1, 1) == Relation::Exact, "Identity");
    require(r.declared_relation(1, 3) == Relation::Derived, "Direct base");
    require(r.declared_relation(1, 4) == Relation::Derived, "Grandparent");
    require(r.declared_relation(4, 1) == Relation::NoDeclaredPath, "Direction");
    require(r.declared_relation(1, 2) == Relation::NoDeclaredPath, "Siblings");
    require(r.declared_relation(6, 4) == Relation::Unresolved, "Dangling chain");
    require(r.declared_relation(6, 5) == Relation::Derived, "Known prefix");
    require(r.declared_relation(99, 99) == Relation::Unresolved, "Missing class");
    require(r.declared_relation(1, 99) == Relation::Unresolved, "Missing target");

    constexpr auto plain = R"({
        "1":{"name":"Child","crc":"10","fields":[]},
        "4":{"name":"Base","crc":"40","fields":[]}
    })";
    const auto b = loader.load(plain);
    require(b.succeeded() && b.format == SchemaFormat::ReRsz &&
            b.statistics.parents.declared == 0 &&
            b.registry->declared_relation(1, 4) == Relation::NoDeclaredPath,
            "No cross-source fallback for matching IDs, names and CRCs");
    const auto c = loader.load(plain, reasy());
    require(c.succeeded() && !c.reasy_metadata, "Headerless REasy input");
    require(r.declared_relation(1, 4) == Relation::Derived, "Keep first registry");
}

void test_research_names()
{
    const SchemaLoader loader;
    constexpr auto legacy = R"({
        "metadata":{"comment":"check arrays","fields":[]},
        "0":{"name":"Shared","crc":0,"fields":[]},
        "1":{"name":"Shared","crc":1,"fields":[]},
        "2":{"name":"Child","parent":"Shared","crc":2,"fields":[]},
        "3":{"name":"Leaf","parent":"Child","crc":3,"fields":[]},
        "4":{"name":"Shared","crc":4,"fields":[]},
        "5":{"name":"Other","parent":"Shared","crc":5,"fields":[]},
        "6":{"name":"Broken","parent":"Missing","crc":6,"fields":[]}
    })";
    auto options = reasy();
    require(!loader.load(legacy, options).succeeded(), "Legacy header requires opt-in");
    constexpr auto repeated = R"({
        "0":{"name":"A","crc":0,"fields":[]},
        "1":{"name":"A","crc":1,"fields":[]}
    })";
    require(loader.load(repeated).status == SchemaLoadStatus::DuplicateClassName &&
            loader.load(repeated, options).status == SchemaLoadStatus::DuplicateClassName,
            "Keep both default name checks");

    options.reasy_research = true;
    auto loaded = loader.load(legacy, options);
    require(loaded.succeeded() && !loaded.reasy_metadata &&
            loaded.reasy_comment == "check arrays", "Do not invent producer flags");
    auto& registry = *loaded.registry;
    const auto& parents = loaded.statistics.parents;
    require(registry.size() == 7 && registry.crc_matches(0, 0) &&
            registry.crc_matches(1, 1) && registry.crc_matches(4, 4) &&
            registry.ambiguous_name_count() == 1, "Retain each ID including zero");
    require(registry.contains("Shared") && !registry.find_by_name("Shared") &&
            registry.find_by_name("Child") && parents.declared == 4 &&
            parents.ambiguous == 2 && parents.missing == 1, "Classify direct edges");
    require(registry.declared_relation(3, 2) == Relation::Derived &&
            registry.declared_relation(3, 0) == Relation::Unresolved &&
            registry.declared_relation(2, 4) == Relation::Unresolved &&
            registry.declared_relation(4, 4) == Relation::Exact, "Stop at ambiguous edge");
    registry.clear();
    require(registry.empty() && registry.ambiguous_name_count() == 0 &&
            !registry.contains("Shared"), "Clear name index");

    for (const auto* invalid : {
        R"({"metadata":{"comment":"","fields":[]}})",
        R"({"metadata":{"comment":false,"fields":[]}})",
        R"({"metadata":{"comment":"a","fields":[{}]}})",
        R"({"metadata":{"comment":"a","fields":[],"complete":false}})",
        R"({"metadata":{"comment":"a","comment":"b","fields":[]}})",
        R"({"1":{"name":"A","crc":1,"fields":[]},"01":{"name":"A","crc":1,"fields":[]}})",
        R"({"1":{"name":"A","parent":"A","crc":1,"fields":[]}})"
    })
    {
        require(!loader.load(invalid, options).succeeded(), "Reject malformed research input");
    }
    options.reject_unknown_field_types = true;
    require(!loader.load(R"({"1":{"name":"A","crc":1,"fields":[
        {"name":"x","type":"Bits","size":1,"align":1}]}})", options).succeeded(),
        "Strict applies in research mode");
    options.format = SchemaFormat::ReRsz;
    require(loader.load(repeated, options).status == SchemaLoadStatus::InvalidInput,
            "No RE_RSZ research exception");
}

void test_repeated_labels()
{
    const auto loaded = SchemaLoader{}.load(R"({
        "d0742287":{"name":"Tone","crc":1,"fields":[
            {"name":"EchoPrevRate","type":"F32","size":4,"align":4},
            {"name":"echoPrevRate","type":"F32","size":4,"align":4},
            {"name":"EchoPrevRate","type":"U8","size":1,"align":1}
        ]}
    })", reasy());
    const auto& repeats = loaded.statistics.repeated_field_names;
    require(loaded.succeeded() && repeats.size() == 1 &&
            repeats[0].class_type_id == 0xd0742287 &&
            repeats[0].first == 0 && repeats[0].repeated == 2,
            "Report both ordinals without replacing either field");
    const auto& fields = loaded.registry->find_by_name("Tone")->fields;
    require(fields.size() == 3 && fields[0].size == 4 && fields[2].size == 1,
            "Distinct descriptors survive repeated names");
}

void test_full_field_lists()
{
    const auto result = SchemaLoader{}.load(R"({
        "a":{"name":"Derived","crc":1,"parent":"Base","fields":[
            {"name":"Inherited","type":"U8","align":1,"size":1},
            {"name":"Local","type":"U32","align":4,"size":4}]},
        "b":{"name":"Base","crc":2,"fields":[
            {"name":"Inherited","type":"U8","align":1,"size":1}]}
    })", reasy());
    require(result.succeeded() && result.statistics.field_count == 3,
            "Do not append parent fields to full dumps");
    const auto* child = result.registry->find_by_name("Derived");
    require(child && child->fields.size() == 2 &&
            child->fields[0].name == "Inherited" && child->fields[1].name == "Local",
            "Keep the original field ordinals");
}

void test_failures()
{
    const SchemaLoader loader;
    for (const auto* input : {
        R"({"metadata":null})",
        R"({"metadata":{"fields":[]}})",
        R"({"metadata":{"complete":1,"resources_identified":true,"fields":[]}})",
        R"({"metadata":{"complete":true,"resources_identified":true,"fields":[{}]}})",
        R"({"metadata":{"complete":true,"complete":false,"fields":[],"resources_identified":true}})",
        R"({"metadata":{},"metadata":{}})",
        R"({"other":{"name":"A","crc":1,"fields":[]}})",
        R"({"1":{"name":"A","parent":null,"crc":1,"fields":[]}})",
        R"({"1":{"name":"A","parent":3,"crc":1,"fields":[]}})",
        R"({"1":{"name":"A","parent":"","crc":1,"fields":[]}})",
        R"({"1":{"name":"A","parent":"X","parent":"Y","crc":1,"fields":[]}})",
        R"({"1":{"name":"A","parent":"A","crc":1,"fields":[]}})",
        R"({"1":{"name":"A","parent":"B","crc":1,"fields":[]},
            "2":{"name":"B","parent":"A","crc":2,"fields":[]}})"
    })
    {
        const auto result = loader.load(input, reasy());
        require(!result.succeeded() && !result.registry && !result.reasy_metadata &&
                !result.error_message.empty(), "Reject invalid schema atomically");
    }
    auto options = reasy();
    options.profile = SchemaProfile::Re2LegacyReRsz56f45a8;
    require(loader.load(full, options).status == SchemaLoadStatus::InvalidInput,
            "No RE2 legacy correction policy in REasy mode");
    options = {};
    options.format = static_cast<SchemaFormat>(99);
    require(loader.load("{}", options).status == SchemaLoadStatus::InvalidInput,
            "Reject unsupported format");
}

void test_unknown_spellings()
{
    for (const auto* name : {"RawBytes", "Bits", " Quaternion", "C16", "MlShape",
                             "Uint4", "Sfix", "Sfix2", "Sfix3", "Ray", "Rect3D"})
    {
        const std::string input =
            std::string(R"({"1":{"name":"A","crc":1,"fields":[{"name":"F","type":")") +
            name + R"(","size":4,"align":4}]}})";
        auto options = reasy();
        const auto result = SchemaLoader{}.load(input, options);
        require(result.succeeded() && result.statistics.unknown_fields.size() == 1 &&
                result.statistics.unknown_fields.front().type_name == name &&
                result.statistics.resolution.unresolved_count == 1,
                "Preserve exact spelling as unresolved");
        options.reject_unknown_field_types = true;
        require(!SchemaLoader{}.load(input, options).succeeded(),
                "Strict inspection must reject unsupported tokens");
    }
}

void test_long_chain()
{
    SchemaRegistry registry;
    constexpr std::uint32_t count = 20000;
    for (std::uint32_t i = 1; i <= count; ++i)
    {
        ClassDefinition node;
        node.type_id = i;
        node.name = std::to_string(i);
        node.parent_name = std::to_string(i + 1);
        require(registry.register_class(std::move(node)) == RegistrationResult::Registered,
                "Build long chain");
    }
    const auto parents = registry.inspect_parents();
    require(!parents.has_cycle && parents.declared == count && parents.missing == 1 &&
            registry.declared_relation(1, count) == Relation::Derived, "Deep walk");

    ClassDefinition end;
    end.type_id = count + 1;
    end.name = std::to_string(count + 1);
    end.parent_name = "2";
    require(registry.register_class(std::move(end)) == RegistrationResult::Registered &&
            registry.inspect_parents().has_cycle &&
            registry.declared_relation(2, 1) == Relation::Cycle, "Bound manual cycle");
}
} // namespace

int main()
{
    try
    {
        test_isolated_sources();
        test_research_names();
        test_repeated_labels();
        test_full_field_lists();
        test_failures();
        test_unknown_spellings();
        test_long_chain();
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
