
#include "reclone/rsz/schema/schema_registry.hpp"

#include <cstdint>
#include <iostream>
#include <string>

using namespace reclone::rsz::schema;

namespace
{

int failures = 0;

void check(bool condition, const std::string& message)
{
    if (!condition)
    {
        std::cerr << "[FAIL] " << message << '\n';
        ++failures;
    }
    else
    {
        std::cout << "[PASS] " << message << '\n';
    }
}

ClassDefinition make_test_class()
{
    ClassDefinition definition;

    definition.type_id = 1001;
    definition.crc = 0xBEEFABCD;
    definition.name = "via.GameObject";
    definition.parent_name = "System.Object";

    FieldDefinition field;
    field.name = "Name";
    field.kind = FieldKind::String;
    field.type_name = "String";
    field.original_type_name = "System.String";
    field.alignment = 4;
    field.size = 4;

    definition.fields.push_back(field);

    return definition;
}

void test_registration()
{
    SchemaRegistry registry;

    check(registry.empty(), "New registry is empty");

    const auto result = registry.register_class(make_test_class());

    check(
        result == RegistrationResult::Registered,
        "Register valid class"
    );

    check(registry.size() == 1, "Registry contains one class");
    check(registry.contains(1001), "Find class by type ID");
    check(registry.contains("via.GameObject"), "Find class by name");
}

void test_lookup()
{
    SchemaRegistry registry;
    registry.register_class(make_test_class());

    const ClassDefinition* by_id = registry.find_by_id(1001);
    const ClassDefinition* by_name =
        registry.find_by_name("via.GameObject");

    check(by_id != nullptr, "Lookup by ID returns class");
    check(by_name != nullptr, "Lookup by name returns class");

    check(
        by_id != nullptr && by_id->name == "via.GameObject",
        "Class name is preserved"
    );

    check(
        by_name != nullptr && by_name->fields.size() == 1,
        "Class fields are preserved"
    );

    check(
        registry.find_by_id(9999) == nullptr,
        "Unknown type ID returns nullptr"
    );

    check(
        registry.find_by_name("Unknown.Class") == nullptr,
        "Unknown class name returns nullptr"
    );
}

void test_duplicate_registration()
{
    SchemaRegistry registry;

    registry.register_class(make_test_class());

    auto duplicate_id = make_test_class();
    duplicate_id.name = "via.OtherClass";

    check(
        registry.register_class(duplicate_id)
            == RegistrationResult::DuplicateTypeId,
        "Reject duplicate type ID"
    );

    auto duplicate_name = make_test_class();
    duplicate_name.type_id = 2002;

    check(
        registry.register_class(duplicate_name)
            == RegistrationResult::DuplicateClassName,
        "Reject duplicate class name"
    );
}

void test_invalid_definition()
{
    SchemaRegistry registry;

    ClassDefinition definition;
    definition.type_id = 3003;

    check(
        registry.register_class(definition)
            == RegistrationResult::InvalidDefinition,
        "Reject class with empty name"
    );

    check(registry.empty(), "Invalid class is not registered");
}

void test_crc()
{
    SchemaRegistry registry;
    registry.register_class(make_test_class());

    check(
        registry.crc_matches(1001, 0xBEEFABCD),
        "Matching class CRC is accepted"
    );

    check(
        !registry.crc_matches(1001, 0x12345678),
        "Mismatching class CRC is rejected"
    );

    check(
        !registry.crc_matches(9999, 0xBEEFABCD),
        "Unknown class CRC does not match"
    );
}

void test_clear()
{
    SchemaRegistry registry;
    registry.register_class(make_test_class());

    registry.clear();

    check(registry.empty(), "Clear removes all classes");
    check(registry.size() == 0, "Cleared registry has zero classes");
    check(!registry.contains(1001), "Cleared registry has no old IDs");
}

} // namespace

int main()
{
    std::cout << "REClone Schema Registry Tests\n\n";

    test_registration();
    test_lookup();
    test_duplicate_registration();
    test_invalid_definition();
    test_crc();
    test_clear();

    std::cout << "\n";

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}
