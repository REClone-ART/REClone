#pragma once

#include <cstdint>
#include <string>

namespace reclone::rsz::schema
{

// Identifies a schema-level RSZ field kind.
//
// These values belong to REClone's independent
// metadata representation.
//
// They must not be interpreted as original
// RE Engine numeric type identifiers or as
// verified binary decoding instructions.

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

    // Special or currently insufficiently
    // understood types
    Data,
    DateTime,
    C8,

    // Additional serialized type identifiers.
    //
    // Append new entries to preserve the existing
    // REClone enumeration values.
    //
    // These identifiers do not establish binary
    // layouts or universal schema type aliases.
    Line,
    LineSegment,
    PlaneXZ,
    Segment,

    // Extended serialized type identifiers.
    //
    // Observed in the verified RE7 legacy
    // and RE4 Remake schema snapshots.
    //
    // Recognition does not imply a verified
    // underlying binary representation.
    Enum,
    Area,
    Cone
};

// Describes one serialized field in an RSZ class.
//
// Field order is significant: fields are serialized
// in schema order.
//
// Original serialized tokens and engine type names
// must remain unchanged during type resolution.

struct FieldDefinition
{
    // Name displayed by the engine or resource editor.
    std::string name;

    // Field kind obtained from the reported
    // serialized metadata token.
    //
    // This is not necessarily the actual binary
    // representation of the field.
    FieldKind kind = FieldKind::Unknown;

    // Original serialized type token from the schema,
    // for example "U32", "Float3" or "Object".
    std::string type_name;

    // Original engine type name,
    // for example "System.UInt32".
    std::string original_type_name;

    // Required alignment in bytes as declared
    // by the original schema.
    std::uint32_t alignment = 1;

    // Field size in bytes as declared by the schema.
    //
    // For arrays, this describes the element type's
    // size where that is how the source defines it.
    std::uint32_t size = 0;

    // Indicates whether this field contains an array.
    bool is_array = false;

    // Indicates whether the field is marked as native.
    bool is_native = false;
};

} // namespace reclone::rsz::schema
