#pragma once

#include "reclone/scene/re3_scene_fields.hpp"

namespace reclone::scene
{
// Row vectors. Translation occupies elements 12..14. Local = S * R * T.
using Matrix = std::array<double, 16>;

struct Transform
{
    std::array<float, 3> position{};
    std::array<float, 4> rotation{0, 0, 0, 1}; // x, y, z, w
    std::array<float, 3> scale{1, 1, 1};
    std::string parent_joint;
    bool same_joints = false;
    bool absolute_scaling = false;
    Matrix local{};
    std::optional<Matrix> world;
    std::string unresolved;
};

struct Camera
{
    float fov;
    float near_plane;
    float far_plane;
    bool vertical;
    float aspect;
};

struct Component
{
    std::size_t slot;
    std::uint32_t instance;
    std::string type;
    std::optional<Camera> camera;
};

struct SceneNode
{
    std::int32_t slot = -1;
    std::int32_t parent = -1;
    std::uint32_t instance = 0;
    std::optional<Identifier> guid; // absent for a folder
    std::int32_t prefab = -1;
    std::string name;
    bool update = false;
    bool draw = false;
    float time_scale = 1;
    std::vector<std::int32_t> children;
    std::vector<Component> components;
    std::optional<Transform> transform;
};

struct FieldLocation
{
    std::size_t instance;
    std::size_t ordinal;
    std::size_t element;
};

struct SceneLink
{
    FieldLocation source;
    InstanceReference target;
    std::optional<std::size_t> external_row;
};

struct ResourceLink
{
    FieldLocation source;
    std::string path;
};

struct SceneGraph
{
    // All hierarchy IDs are object-table slots, never indices into nodes.
    std::vector<SceneNode> nodes;
    std::vector<std::int32_t> roots;
    std::vector<SceneLink> references;
    std::vector<ResourceLink> resources;

    // Rebuild child lists and evaluate each parent before its children.
    // Malformed hierarchies and invalid numeric transforms throw.
    void update_transforms();
};

// Use the same validated non-RT scene, trace and registry as decode_re3_fields.
// Unresolved joint and absolute-scale dependencies retain local values.
[[nodiscard]] SceneGraph build_re3_graph(const Re3Scene& scene, const SceneFieldTrace& trace,
                                         const rsz::schema::SchemaRegistry& registry);
} // namespace reclone::scene
