#include "reclone/scene/re3_scene_fields.hpp"
#include "reclone/core/binary_reader.hpp"
#include "../core/utf16.hpp"

#include <algorithm>
#include <bit>
#include <span>
#include <utility>

namespace reclone::scene
{
namespace
{
using namespace rsz::schema;
using K = FieldKind;

// Limit the expanded trace as well as the original file. In particular,
// repeated class IDs must not multiply a long descriptor list without bound.
constexpr std::size_t max_fields = 65536;
constexpr std::size_t max_values = 131072;
constexpr std::size_t max_array = 65536;
constexpr std::size_t max_units = 65536;

class Walker
{
public:
    Walker(const Re3Scene& scene, const SchemaRegistry& registry)
        : scene_(scene), registry_(registry), reader_(std::as_bytes(std::span(scene.rsz.data))) {}

    SceneFieldTrace run()
    {
        const auto& doc = scene_.rsz;
        const auto& h = doc.header;
        if (h.version != 16 || !h.data_offset || *h.data_offset > doc.raw_data.size() ||
            doc.raw_data.size() - *h.data_offset != doc.data.size() ||
            doc.raw_data.size() > rsz::re3_file_limit ||
            scene_.rsz_offset() > rsz::re3_file_limit - doc.raw_data.size() ||
            doc.instances.empty() || doc.instances.size() > rsz::re3_table_limit ||
            h.instance_count != doc.instances.size() || h.userdata_count != scene_.external.size() ||
            doc.instances[0].type_id != 0 || doc.instances[0].crc != 0)
        {
            fail("layout", "Expected a validated RE3 scene with standard RSZ v16 data.");
        }
        origin_ = scene_.rsz_offset() + static_cast<std::size_t>(*h.data_offset);
        trace_.instances.resize(doc.instances.size());
        classes_.resize(doc.instances.size());
        // Establish every identity before walking any values, including forward
        // references and records whose field data lives in an external USER.
        for (std::size_t i = 1; i < doc.instances.size(); ++i)
        {
            instance_ = i;
            const auto& row = doc.instances[i];
            const auto* cls = row.type_id ? registry_.find_by_id(*row.type_id) : nullptr;
            if (!cls || !*row.type_id || row.crc != cls->crc)
            {
                fail("identity", "Instance type or CRC disagrees with the schema.");
            }
            classes_[i] = cls;
        }
        for (std::size_t i = 0; i < scene_.external.size(); ++i)
        {
            const auto index = scene_.external[i].instance;
            instance_ = index;
            if (!index || index >= classes_.size() || trace_.instances[index].external_row)
            {
                fail("external", "Invalid or duplicate external UserData instance.");
            }
            trace_.instances[index].external_row = i;
        }
        for (std::size_t i = 1; i < classes_.size(); ++i)
        {
            instance_ = i;
            auto& out = trace_.instances[i];
            if (out.external_row)
            {
                continue;
            }
            const auto& fields = classes_[i]->fields;
            if (fields.size() > max_fields - trace_.field_count)
            {
                fail("limit", "Scene field budget exceeded.");
            }
            trace_.field_count += fields.size();
            out.fields.reserve(fields.size());
            for (std::size_t j = 0; j < fields.size(); ++j)
            {
                ordinal_ = j;
                out.fields.push_back(field(fields[j]));
            }
            ordinal_.reset();
        }
        instance_.reset();
        if (!reader_.eof())
        {
            fail("tail", "Unexplained bytes after the last scene field.");
        }
        trace_.consumed_bytes = reader_.position();
        return std::move(trace_);
    }

private:
    const Re3Scene& scene_;
    const SchemaRegistry& registry_;
    core::BinaryReader reader_;
    std::size_t origin_ = 0;
    std::size_t units_left_ = 2u * 1024u * 1024u;
    std::optional<std::size_t> instance_, ordinal_, element_;
    std::vector<const ClassDefinition*> classes_;
    SceneFieldTrace trace_;

    [[noreturn]] void fail(const char* code, const char* message,
                           std::optional<std::size_t> at = {}) const
    {
        throw FieldError{code, message, at.value_or(reader_.position()), instance_, ordinal_, element_};
    }

    FieldSpan start(std::size_t alignment, std::size_t width)
    {
        // The aligned position is measured in the SCN file. Neither the
        // RSZ signature nor the start of an instance is an alignment base.
        const auto rem = (origin_ + reader_.position()) % alignment;
        const auto gap = rem ? alignment - rem : 0;
        if (gap > reader_.remaining() || width > reader_.remaining() - gap)
        {
            fail("truncated", "Field or alignment gap extends beyond the scene.");
        }
        reader_.skip(gap);
        trace_.gap_bytes += gap;
        return {reader_.position(), width, gap};
    }

    DecodedField field(const FieldDefinition& f)
    {
        if (!std::has_single_bit(f.alignment) || f.alignment > 16 || !f.size || f.size > 256)
        {
            fail("descriptor", "Invalid field alignment or extent.");
        }
        DecodedField out;
        std::size_t count = 1;
        if (f.is_array)
        {
            out.count = start(4, 4);
            count = reader_.read_u32();
            if (count > max_array)
            {
                fail("limit", "Array count exceeds the scene budget.", out.count->offset);
            }
            if (count > reader_.remaining() / f.size)
            {
                fail("truncated", "Array cannot fit in the remaining payload.", out.count->offset);
            }
        }
        if (count > max_values - trace_.value_count)
        {
            fail("limit", "Scene element budget exceeded.");
        }
        trace_.value_count += count;
        out.values.reserve(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            if (f.is_array)
            {
                element_ = i;
            }
            auto span = start(f.alignment, f.size);
            auto value = read(f);
            span.size = reader_.position() - span.offset;
            out.values.push_back({span, std::move(value)});
        }
        element_.reset();
        return out;
    }

    std::string string()
    {
        const auto pos = reader_.position();
        const auto count = reader_.read_u32();
        if (!count)
        {
            return {};
        }
        if (count > max_units || count > units_left_)
        {
            fail("limit", "UTF-16 length exceeds the scene budget.", pos);
        }
        if (count > reader_.remaining() / 2)
        {
            fail("truncated", "UTF-16 field exceeds the payload.", pos);
        }
        units_left_ -= count;
        const auto end = reader_.position() + count * 2;
        auto text = core::detail::read_utf16_z([&]() {
            if (reader_.position() == end)
            {
                fail("utf16", "Counted string has no terminator.", pos);
            }
            return reader_.read_u16();
        }, [&](const char* reason) { fail("utf16", reason, pos); });
        if (reader_.position() != end)
        {
            fail("utf16", "Counted string contains an early terminator.", pos);
        }
        return text;
    }

    InstanceReference reference(const FieldDefinition& f)
    {
        const auto index = reader_.read_u32();
        if (index >= classes_.size())
        {
            fail("reference", "Instance reference is out of range.", reader_.position() - 4);
        }
        auto relation = DeclaredRelation::Unresolved;
        if (index)
        {
            if (const auto* expected = registry_.find_by_name(f.original_type_name))
            {
                relation = registry_.declared_relation(classes_[index]->type_id, expected->type_id);
            }
        }
        return {index, relation};
    }

    SceneValue read(const FieldDefinition& f)
    {
        const auto width = [&](std::size_t size) {
            if (f.size != size)
            {
                fail("descriptor", "Field width disagrees with its serialized type.");
            }
        };
        auto floats = [&](std::size_t lanes, std::size_t stored) {
            width(4 * stored);
            std::vector<float> result(lanes);
            for (auto& v : result) v = reader_.read_f32();
            reader_.skip((stored - lanes) * 4);
            return result;
        };
        switch (f.kind)
        {
        case K::Boolean:
        {
            width(1);
            const auto b = reader_.read_u8();
            if (b > 1) fail("boolean", "Invalid Bool byte.", reader_.position() - 1);
            return b != 0;
        }
        case K::S8:  width(1); return std::int64_t{reader_.read_i8()};
        case K::S16: width(2); return std::int64_t{reader_.read_i16()};
        case K::S32: width(4); return std::int64_t{reader_.read_i32()};
        case K::S64: width(8); return reader_.read_i64();
        case K::U8:  width(1); return std::uint64_t{reader_.read_u8()};
        case K::U16: width(2); return std::uint64_t{reader_.read_u16()};
        case K::U32: width(4); return std::uint64_t{reader_.read_u32()};
        case K::U64: width(8); return reader_.read_u64();
        case K::F32: width(4); return reader_.read_f32();
        case K::F64: width(8); return reader_.read_f64();
        case K::String:
        case K::Resource: width(4); return string();
        case K::ObjectReference:
        case K::UserData: width(4); return reference(f);
        case K::Guid:
        case K::GameObjectReference:
        case K::Uri:
        {
            width(16);
            Identifier id{};
            for (auto& b : id) b = reader_.read_u8();
            return id;
        }
        case K::Vec2: return floats(2, 4);
        case K::Vec3: return floats(3, 4);
        case K::Vec4:
        case K::Quaternion:
        case K::Float4: return floats(4, 4);
        case K::Float3: return floats(3, 3);
        case K::Range:
        case K::Float2: return floats(2, 2);
        case K::Mat4: return floats(16, 16);
        case K::Int2:
        case K::RangeI:
            width(8);
            return std::vector<std::int32_t>{reader_.read_i32(), reader_.read_i32()};
        case K::Uint2:
            width(8);
            return std::vector<std::uint32_t>{reader_.read_u32(), reader_.read_u32()};
        case K::Color:
            width(4);
            return std::vector<std::uint32_t>{reader_.read_u8(), reader_.read_u8(),
                                              reader_.read_u8(), reader_.read_u8()};
        // These are fixed-width records in the pinned profile. Retain the
        // exact bytes without guessing component semantics or nested objects.
        case K::Aabb: case K::Area: case K::Capsule: case K::Cylinder:
        case K::DateTime: case K::KeyFrame: case K::Line: case K::LineSegment:
        case K::Obb: case K::PlaneXZ: case K::Point: case K::Rect: case K::Segment:
        case K::Size: case K::Sphere: case K::Triangle:
            break;
        default:
            if (f.type_name != "RawBytes" && f.type_name != "Bits")
            {
                fail("unsupported", "No safe field layout for this descriptor.");
            }
        }
        reader_.skip(f.size);
        ++trace_.opaque_count;
        return std::monostate{};
    }
};
} // namespace

SceneFieldResult decode_re3_fields(const Re3Scene& scene, const SchemaRegistry& registry)
{
    try
    {
        return Walker(scene, registry).run();
    }
    catch (const FieldError& error)
    {
        return error;
    }
}
} // namespace reclone::scene
