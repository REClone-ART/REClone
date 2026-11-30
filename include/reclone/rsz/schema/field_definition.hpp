
#pragma once

#include <cstdint>
#include <string>

namespace reclone::rsz::schema
{

// Identifies the serialized type of an RSZ field.
//
// This enum describes schema-level field types.
// It does not represent the decoded runtime value.
enum class FieldKind : std::uint8_t
{
    Unknown,

    // Primitive types
    Boolean,
    S8,
    S16,
    S32,
    S64,
    U8,
    U16,
    U32,
    U64,
    F16,
    F32,
    F64,

    // Strings and identifiers
    String,
    Guid,

    // References
    ObjectReference,
    UserData,
    GameObjectReference,
    Resource,
    Uri,

    // Vector and matrix types
    Float2,
    Float3,
    Float4,
    Int2,
    Int3,
    Int4,
    Uint2,
    Uint3,
    Vec2,
    Vec3,
    Vec4,
    Half4,
    Mat4,
    Quaternion,

    // Geometric and structured types
    Aabb,
    Capsule,
    Color,
    Cylinder,
    Frustum,
    KeyFrame,
    Obb,
    Plane,
    Point,
    Position,
    Range,
    RangeI,
    Rect,
    RuntimeType,
    Size,
    Sphere,
    Struct,
    Triangle,

    // Special or currently insufficiently understood types
    Data,
    DateTime,
    C8
};

// Describes one serialized field in an RSZ class.
//
// Field order is significant: fields are serialized in schema order.
// Unknown type tokens and original engine type names must be preserved.
struct FieldDefinition
{
    // Name displayed by the engine or resource editor.
    std::string name;

    // Interpreted RE Engine field kind.
    FieldKind kind = FieldKind::Unknown;

    // Original serialized type token from the schema,
    // for example "U32", "Float3" or "Object".
    std::string type_name;

    // Original engine type name,
    // for example "System.UInt32".
    std::string original_type_name;

    // Required alignment in bytes.
    std::uint32_t alignment = 1;

    // Field size in bytes as declared by the schema.
    // For arrays, this describes the element type's size
    // where that is how the source schema defines it.
    std::uint32_t size = 0;

    // Indicates whether this field contains an array.
    bool is_array = false;

    // Indicates whether the field is marked as native.
    bool is_native = false;
};

} // namespace reclone::rsz::schema
