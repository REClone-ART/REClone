#include "reclone/scene/re3_scene_fields.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace
{
using namespace reclone::scene;
using namespace reclone::rsz::schema;
using K = FieldKind;
using Bytes = std::vector<std::uint8_t>;

void check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

FieldDefinition field(K kind, unsigned width, unsigned align, bool array = false)
{
    FieldDefinition f;
    f.kind = kind;
    f.size = width;
    f.alignment = align;
    f.is_array = array;
    return f;
}

SchemaRegistry registry(std::vector<FieldDefinition> fields)
{
    SchemaRegistry result;
    ClassDefinition cls;
    cls.type_id = 1;
    cls.crc = 42;
    cls.name = "Parent";
    cls.fields = std::move(fields);
    result.register_class(std::move(cls));
    ClassDefinition other;
    other.name = "Child";
    other.type_id = 2;
    other.crc = 43;
    other.parent_name = "Parent";
    other.fields.push_back(field(K::U32, 4, 4));
    result.register_class(std::move(other));
    return result;
}

// Isolate the field walker from the already-tested envelope parser.
Re3Scene document(const Bytes& data, std::size_t base = 64)
{
    Re3Scene scene;
    scene.prefix.resize(base);
    auto& doc = scene.rsz;
    doc.header.version = 16;
    doc.header.instance_count = 2;
    doc.header.data_offset = 64;
    doc.header.userdata_count = 0;
    doc.raw_data.resize(64);
    doc.raw_data.insert(doc.raw_data.end(), data.begin(), data.end());
    doc.data = data;
    doc.instances = {{0, 0, {}, {}}, {1, 42, {}, {}}};
    return scene;
}

void rejects(const Re3Scene& scene, const SchemaRegistry& types, const char* code)
{
    const auto result = decode_re3_fields(scene, types);
    const auto* error = std::get_if<FieldError>(&result);
    check(error && error->code == code && error->payload_offset <= scene.rsz.data.size(),
          "Missing diagnostic or unexpected partial success.");
}

void spans()
{
    const auto types = registry({field(K::Boolean, 1, 1), field(K::S16, 2, 2),
        field(K::Vec3, 16, 16, true), field(K::U8, 1, 1), field(K::String, 4, 4),
        field(K::F64, 8, 8), field(K::S64, 8, 8), field(K::U64, 8, 8)});
    // The empty Vec3 array ends at 8. There must be no element alignment.
    Bytes data{1, 0xd0, 0xfe, 0xff, 0, 0, 0, 0, 55, 1, 2, 3,
               3, 0, 0, 0, 0x3d, 0xd8, 0xf7, 0xdc, 0, 0, 0xaa, 0xbb,
               0, 0, 0, 0, 0, 0, 0xf0, 0x3f};
    data.insert(data.end(), 16, 0xff);
    const auto result = std::get<SceneFieldTrace>(decode_re3_fields(document(data), types));
    const auto& f = result.instances.at(1).fields;
    check(result.field_count == 8 && result.value_count == 7 &&
          result.gap_bytes == 6 && result.consumed_bytes == data.size(), "Invalid trace totals.");
    check(f[2].values.empty() && f[3].values[0].span.offset == 8, "Empty array moved cursor.");
    check(std::get<std::int64_t>(f[1].values[0].value) == -2 &&
          std::get<std::string>(f[4].values[0].value) == "\xf0\x9f\x93\xb7" &&
          std::get<double>(f[5].values[0].value) == 1.0 &&
          std::get<std::int64_t>(f[6].values[0].value) == -1 &&
          std::get<std::uint64_t>(f[7].values[0].value) == UINT64_MAX, "Value mismatch.");
    for (std::size_t n = 0; n < data.size(); ++n)
    {
        rejects(document(Bytes(data.begin(), data.begin() + n)), types, "truncated");
    }
    const auto vectors = registry({field(K::Vec3, 16, 16)});
    for (unsigned residue = 0; residue < 16; ++residue)
    {
        const auto gap = (16 - residue) % 16;
        Bytes bytes(gap, 0x55);
        bytes.resize(gap + 16);
        bytes[gap + 2] = 0x80;
        bytes[gap + 3] = 0x3f;
        const auto r = decode_re3_fields(document(bytes, 64 + residue), vectors);
        const auto& v = std::get<SceneFieldTrace>(r).instances.at(1).fields.at(0).values.at(0);
        check(v.span.gap == gap && std::get<std::vector<float>>(v.value)[0] == 1,
              "Vector alignment must use the absolute file offset.");
    }
}

void references()
{
    auto f = field(K::ObjectReference, 4, 4, true);
    f.original_type_name = "Parent";
    const auto types = registry({f});
    auto doc = document({4,0,0,0, 2,0,0,0, 0,0,0,0, 1,0,0,0, 2,0,0,0});
    doc.rsz.header.instance_count = 3;
    doc.rsz.instances.push_back({2, 43, {}, {}});
    doc.external.push_back({2, 0, {}});
    doc.rsz.header.userdata_count = 1;
    const auto result = std::get<SceneFieldTrace>(decode_re3_fields(doc, types));
    const auto& refs = result.instances.at(1).fields.at(0).values;
    check(std::get<InstanceReference>(refs[0].value).relation == DeclaredRelation::Derived &&
          std::get<InstanceReference>(refs[1].value).index == 0 &&
          std::get<InstanceReference>(refs[2].value).relation == DeclaredRelation::Exact &&
          std::get<InstanceReference>(refs[3].value).index == 2, "Reference identities lost.");
    check(result.instances[2].external_row == 0 && result.instances[2].fields.empty(),
          "External instance consumed bytes.");
    doc.rsz.instances[2].crc = 44;
    rejects(doc, types, "identity");
    doc.rsz.instances[2].crc = 43;
    doc.external.push_back(doc.external.front());
    doc.rsz.header.userdata_count = 2;
    rejects(doc, types, "external");
}

void controls()
{
    const auto strings = registry({field(K::Resource, 4, 4)});
    rejects(document({1,0,0,0, 65,0}), strings, "utf16");
    rejects(document({2,0,0,0, 0,0, 0,0}), strings, "utf16");
    rejects(document({2,0,0,0, 0,0xd8, 0,0}), strings, "utf16");
    rejects(document({1,0,0,0, 0,0xdc}), strings, "utf16");
    rejects(document({0xff,0xff,0xff,0xff}), strings, "limit");
    rejects(document({2}), registry({field(K::Boolean, 1, 1)}), "boolean");
    rejects(document({0,0,0,0}), registry({field(K::Unknown, 4, 4)}), "unsupported");
    rejects(document({0,0,0,0}), registry({field(K::U64, 4, 4)}), "descriptor");
    rejects(document({0}), registry({field(K::U8, 1, 0)}), "descriptor");
    rejects(document({0}), registry({field(K::U8, 1, 3)}), "descriptor");
    rejects(document({0xff,0xff,0xff,0xff}), registry({field(K::U8, 1, 1, true)}), "limit");
    rejects(document({1,0,0,0, 1}), registry({field(K::Struct, 1, 1, true)}), "unsupported");
    rejects(document({0}), registry({}), "tail");
    rejects(document({2,0,0,0}), registry({field(K::UserData, 4, 4)}), "reference");
    auto raw = field(K::Unknown, 4, 4);
    raw.type_name = "RawBytes";
    auto trace = std::get<SceneFieldTrace>(decode_re3_fields(
        document({1,2,3,4,0,0,0x80,0x7f}), registry({raw, field(K::F32, 4, 4)})));
    const auto& fields = trace.instances[1].fields;
    check(trace.opaque_count == 1 && std::holds_alternative<std::monostate>(fields[0].values[0].value)
          && std::isinf(std::get<float>(fields[1].values[0].value)), "Opaque span or infinity lost.");
}
} // namespace

int main()
{
    spans();
    references();
    controls();
}
