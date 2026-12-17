#include "reclone/user/re3_rank_fields.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
using namespace reclone::rsz::schema;
using namespace reclone::user;

void check(bool ok, const char* message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}

// Offline unit fixture. The CLI integration suite checks the actual pin.
FieldDefinition field(std::string token, bool array = false, std::string target = {})
{
    FieldDefinition f;
    f.size = f.alignment = token == "Bool" ? 1u : 4u;
    f.type_name = std::move(token);
    f.original_type_name = std::move(target);
    f.is_array = array;
    return f;
}

SchemaRegistry fixture_schema(FieldDefinition first = field("F32"))
{
    SchemaRegistry registry;
    auto add = [&](ClassDefinition definition) {
        check(registry.register_class(std::move(definition)) == RegistrationResult::Registered,
              "fixture registration");
    };
    const auto number = field("F32");
    const auto integer = field("S32");
    const auto values = field("F32", true);
    const auto points = field("Object", true, "Point");
    const auto difficulty = field("Object", false, "Difficulty");
    add({0x9bdb0389, 0x115937d0, "Difficulty", {}, false, {first, number, number}});
    add({0xab850fe3, 0x50cc7ace, "Point", {}, false, {integer, number, field("Bool")}});
    ClassDefinition root{0xea1ef438, 0x2e1d92af, "Rank", {}, false,
        {difficulty, difficulty, difficulty, difficulty, difficulty, integer,
         values, values, values, points, points, points, points, number, points}};
    root.fields.resize(24, values);
    root.fields.push_back(number);
    add(std::move(root));
    return registry;
}

Re3UserDocument control()
{
    Re3UserDocument doc;
    auto& rsz = doc.rsz;
    rsz.header.version = 16;
    rsz.header.userdata_count = 0;
    rsz.header.data_offset = 96;
    rsz.object_table = {3};
    rsz.instances = {{0, 0, {}, {}}, {0x9bdb0389, 0x115937d0, {}, {}},
                     {0xab850fe3, 0x50cc7ace, {}, {}}, {0xea1ef438, 0x2e1d92af, {}, {}}};
    auto& bytes = rsz.data;
    bytes.resize(128);
    bytes[3] = 0x80; // negative zero
    std::fill_n(bytes.begin() + 12, 4, 0xff); // -1
    bytes[20] = 1;
    bytes[21] = 0xa5;
    for (int i = 0; i < 5; ++i)
    {
        bytes[24 + 4 * i] = 1;
    }
    bytes[60] = 1; // one point
    bytes[64] = 2;
    return doc;
}

RankTrace observe(Re3UserDocument doc, const SchemaRegistry& schema)
{
    // Keep the declared extent consistent even for truncation tests.
    doc.rsz.raw_data.resize(*doc.rsz.header.data_offset + doc.rsz.data.size());
    return observe_rank_fields(doc, schema);
}

void reject(const Re3UserDocument& doc, const SchemaRegistry& schema, const char* reason)
{
    try
    {
        (void)observe(doc, schema);
    }
    catch (const std::runtime_error& error)
    {
        if (std::string(error.what()).find(reason) != std::string::npos)
        {
            return;
        }
        throw;
    }
    throw std::runtime_error(std::string("missing rejection: ") + reason);
}
} // namespace

int main()
try
{
    const auto schema = fixture_schema();
    const auto original = control();
    const auto trace = observe(original, schema);
    const auto& rows = trace.rows;
    check(rows.size() == 32 && trace.field_count == 31 && trace.arrays == 17 &&
          trace.references == 6 && trace.gap_bytes == 3, "trace totals");
    check(rows[0].bits == 0x80000000 && std::get<std::int32_t>(rows[3].value) == -1 &&
          std::get<bool>(rows[5].value), "scalar values");
    check(rows[6].payload_offset == 24 && rows[6].gap_before == 3 &&
          rows[6].target_type == "Difficulty", "gap and alias");
    check(rows[16].element == 0 && rows[16].target_type == "Point" &&
          rows.back().payload_offset == 124, "array and tail");

    for (std::size_t n = 0; n < original.rsz.data.size(); ++n)
    {
        auto doc = original;
        doc.rsz.data.resize(n);
        reject(doc, schema, n >= 64 && n < 68 ? "array exceeds" : "Truncated");
    }
    for (const auto index : {0, 2, 3, 4})
    {
        auto doc = original;
        doc.rsz.data[24] = static_cast<std::uint8_t>(index);
        reject(doc, schema, "reference target");
    }
    auto doc = original;
    doc.rsz.data[20] = 2;
    reject(doc, schema, "Bool");
    doc = original;
    doc.rsz.data.push_back(0);
    reject(doc, schema, "Unexplained");
    doc = original;
    doc.rsz.data[60] = 0;
    doc.rsz.data.erase(doc.rsz.data.begin() + 64, doc.rsz.data.begin() + 68);
    reject(doc, schema, "Unreferenced");
    doc = original;
    std::fill_n(doc.rsz.data.begin() + 48, 4, 0xff);
    reject(doc, schema, "array exceeds");
    doc = original;
    doc.rsz.data[49] = 0x80; // 32768 elements with sufficient bytes
    doc.rsz.data.resize(128 + 32768 * 4);
    reject(doc, schema, "row budget");
    doc = original;
    doc.rsz.instances[1].crc = 0;
    reject(doc, schema, "CRC");
    doc = original;
    doc.rsz.object_table = {2};
    reject(doc, schema, "root");
    doc = original;
    doc.rsz.header.userdata_count = 1;
    reject(doc, schema, "container");
    doc = original;
    doc.prefix.resize(1);
    reject(doc, schema, "origin");
    auto bad = field("F32");
    bad.alignment = 0;
    reject(original, fixture_schema(bad), "descriptor");
    reject(original, fixture_schema(field("Data")), "descriptor");
    reject(original, fixture_schema(field("Bool", true)), "descriptor");
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
