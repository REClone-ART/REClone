#include "reclone/user/re3_rank_export.hpp"
#include "reclone/user/re3_rank_fields.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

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

// Exercise real envelope parsing, offsets and inverse edits with the offline
// registry. The CLI suite independently checks names against the actual pin.
void test_exports(const SchemaRegistry& schema)
{
    const auto doc = control();
    std::vector<std::uint8_t> bytes(58 + 86);
    auto put = [&](std::size_t offset, std::uint32_t value) {
        for (std::size_t i = 0; i < 4; ++i)
        {
            bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (8 * i));
        }
    };
    put(0, 0x00525355);
    put(32, 58);
    put(40, 0x76543210);
    put(58, 0x005a5352);
    put(62, 16);
    put(66, 1);
    put(70, 4);
    put(82, 52);
    put(90, 86);
    put(98, 86);
    put(106, 3);
    for (std::size_t i = 0; i < 4; ++i)
    {
        const auto& instance = doc.rsz.instances[i];
        put(110 + 8 * i, *instance.type_id);
        put(114 + 8 * i, *instance.crc);
    }
    bytes.back() = 0xca;
    bytes.insert(bytes.end(), doc.rsz.data.begin(), doc.rsz.data.end());
    put(144 + 48, 1); // insert one F32 before the other arrays
    bytes.insert(bytes.begin() + 144 + 52, {0, 0, 0x80, 0x3f});
    const auto original = bytes;
    const auto noop = prepare_rank_export(bytes, schema);
    check(noop.bytes == original && !noop.changed_bytes && !noop.file_offset, "no-op export");
    auto round_trip = [&](RankEdit edit, std::size_t offset, std::size_t width) {
        const auto result = prepare_rank_export(bytes, schema, edit);
        auto expected = original;
        for (std::size_t i = 0; i < width; ++i)
        {
            expected[offset + i] = static_cast<std::uint8_t>(edit.replacement_bits >> (8 * i));
        }
        check(bytes == original && result.bytes == expected && result.file_offset == offset &&
              result.changed_bytes > 0, "edit escaped its span");
        std::swap(edit.expected_bits, edit.replacement_bits);
        check(prepare_rank_export(result.bytes, schema, edit).bytes == original, "inverse edit");
    };
    round_trip({1, 0, {}, "", "F32", 0x80000000, 0}, 144, 4);
    round_trip({2, 0, {}, "", "S32", 0xffffffff, 0x12345678}, 156, 4);
    round_trip({2, 2, {}, "", "Bool", 1, 0}, 164, 1);
    round_trip({3, 6, 0, "", "F32", 0x3f800000, 0xbf800000}, 196, 4);

    auto fail = [&](const RankEdit& edit) {
        try
        {
            (void)prepare_rank_export(bytes, schema, edit);
        }
        catch (const std::runtime_error&)
        {
            check(bytes == original, "failed edit changed source");
            return;
        }
        throw std::runtime_error("invalid edit accepted");
    };
    fail({1, 0, {}, "", "F32", 0x80000000, 0x7fc00000});
    fail({2, 2, {}, "", "Bool", 1, 2});
    fail({2, 2, {}, "", "Bool", 1, 1});
    fail({2, 2, {}, "", "Bool", 0, 1});
    fail({2, 2, {}, "other", "Bool", 1, 0});
    fail({3, 0, {}, "", "Object", 1, 2});
    fail({3, 6, {}, "", "count", 1, 0});
    fail({3, 6, 1, "", "F32", 0x3f800000, 0});
    fail({3, 6, 0, "", "S32", 0x3f800000, 0});
    put(144, 0x7fc01234);
    check(prepare_rank_export(bytes, schema).bytes == bytes, "untouched NaN payload");
}
} // namespace

int main()
try
{
    const auto schema = fixture_schema();
    test_exports(schema);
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
