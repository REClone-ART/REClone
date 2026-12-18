#include "reclone/scene/scene_graph.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace reclone::scene
{
namespace
{
Matrix local_matrix(const Transform& t)
{
    // REE-Content-Editor's Transform.cs uses scale, quaternion, translation
    // and post-multiplies the parent. See third_party/references for notices.
    const auto [x, y, z, w] = std::array<double, 4>{
        t.rotation[0], t.rotation[1], t.rotation[2], t.rotation[3]};
    const double norm = x*x + y*y + z*z + w*w;
    if (!std::isfinite(norm) || norm < 1e-12)
        throw std::invalid_argument("Invalid scene quaternion.");
    const auto k = 2.0 / norm;
    Matrix m{
        1-k*(y*y+z*z), k*(x*y+z*w), k*(x*z-y*w), 0,
        k*(x*y-z*w), 1-k*(x*x+z*z), k*(y*z+x*w), 0,
        k*(x*z+y*w), k*(y*z-x*w), 1-k*(x*x+y*y), 0,
        t.position[0], t.position[1], t.position[2], 1
    };
    for (std::size_t i = 0; i < 12; ++i) m[i] *= t.scale[i / 4];
    for (double v : m)
        if (!std::isfinite(v)) throw std::invalid_argument("Non-finite local transform.");
    return m;
}

Matrix compose(const Matrix& local, const Matrix& parent)
{
    Matrix result{};
    for (std::size_t i = 0; i < 4; ++i)
        for (std::size_t j = 0; j < 4; ++j)
        {
            double& v = result[4*i+j];
            for (std::size_t k = 0; k < 4; ++k) v += local[4*i+k] * parent[4*k+j];
            if (!std::isfinite(v)) throw std::invalid_argument("World transform overflow.");
        }
    return result;
}

template<class T>
const T& scalar(const InstanceFields& instance, std::size_t ordinal)
{
    const auto& field = instance.fields.at(ordinal);
    if (!field.count && field.values.size() == 1)
        if (const auto* v = std::get_if<T>(&field.values.front().value)) return *v;
    throw std::invalid_argument("Unexpected scene field layout.");
}

template<std::size_t N>
std::array<float, N> vector_value(const InstanceFields& instance, std::size_t ordinal)
{
    const auto& v = scalar<std::vector<float>>(instance, ordinal);
    if (v.size() != N) throw std::invalid_argument("Unexpected transform vector size.");
    std::array<float, N> out{};
    std::copy(v.begin(), v.end(), out.begin());
    return out;
}
} // namespace

void SceneGraph::update_transforms()
{
    std::vector<SceneNode*> by_slot;
    roots.clear();
    for (auto& node : nodes)
    {
        if (node.slot < 0 || static_cast<std::size_t>(node.slot) >= rsz::re3_table_limit)
            throw std::invalid_argument("Invalid node slot.");
        const auto id = static_cast<std::size_t>(node.slot);
        if (id >= by_slot.size()) by_slot.resize(id + 1);
        if (by_slot[id]) throw std::invalid_argument("Duplicate node slot.");
        by_slot[id] = &node;
        node.children.clear();
    }
    for (auto& node : nodes)
    {
        if (node.parent == -1) roots.push_back(node.slot);
        else
        {
            const auto parent = static_cast<std::size_t>(node.parent);
            if (parent >= by_slot.size() || !by_slot[parent] || (!node.guid && by_slot[parent]->guid))
                throw std::invalid_argument("Invalid scene parent.");
            by_slot[parent]->children.push_back(node.slot);
        }
    }
    auto queue = roots;
    for (std::size_t i = 0; i < queue.size(); ++i)
    {
        auto& node = *by_slot[queue[i]];
        for (auto child : node.children) queue.push_back(child);
        if (!node.transform) continue;
        auto& t = *node.transform;
        t.local = local_matrix(t);
        t.unresolved.clear();
        t.world.reset();
        const auto* parent = node.parent == -1 ? nullptr : by_slot[node.parent];
        if (!parent || !parent->guid) t.world = t.local;
        else if (!parent->transform || !parent->transform->world) t.unresolved = "parent-transform";
        else if (!t.parent_joint.empty() || t.same_joints) t.unresolved = "joint-binding";
        else if (t.absolute_scaling) t.unresolved = "absolute-scaling";
        else t.world = compose(t.local, *parent->transform->world);
    }
    if (queue.size() != nodes.size()) throw std::invalid_argument("Cycle in scene hierarchy.");
}

SceneGraph build_re3_graph(const Re3Scene& scene, const SceneFieldTrace& trace,
                           const rsz::schema::SchemaRegistry& registry)
{
    const auto& doc = scene.rsz;
    if (trace.instances.size() != doc.instances.size())
        throw std::invalid_argument("Scene trace size mismatch.");
    SceneGraph graph;
    auto type = [&](std::size_t i) -> const rsz::schema::ClassDefinition& {
        const auto& info = doc.instances.at(i);
        const auto* cls = registry.find_by_id(info.type_id.value());
        if (!i || !cls || cls->crc != info.crc)
            throw std::invalid_argument("Missing verified scene type.");
        return *cls;
    };
    std::vector<bool> owned(doc.instances.size());
    auto claim = [&](std::size_t slot) {
        const auto id = doc.object_table.at(slot);
        if (!id || owned.at(id) || trace.instances.at(id).external_row)
            throw std::invalid_argument("Invalid or repeated scene instance ownership.");
        owned[id] = true;
        return id;
    };
    auto add = [&](std::int32_t slot, std::int32_t parent, bool folder) -> SceneNode& {
        auto& node = graph.nodes.emplace_back();
        node.slot = slot;
        node.parent = parent;
        node.instance = claim(slot);
        if (type(node.instance).name != (folder ? "via.Folder" : "via.GameObject"))
            throw std::invalid_argument("Unexpected type for scene node.");
        const auto& data = trace.instances.at(node.instance);
        node.name = scalar<std::string>(data, 0);
        node.update = scalar<bool>(data, 2);
        node.draw = scalar<bool>(data, 3);
        if (!folder) node.time_scale = scalar<float>(data, 4);
        return node;
    };
    for (const auto& folder : scene.folders) add(folder.id, folder.parent, true);
    for (const auto& object : scene.objects)
    {
        auto& node = add(object.id, object.parent, false);
        node.guid = object.guid;
        node.prefab = object.prefab;
        for (std::size_t j = 1; j <= object.component_count; ++j)
        {
            const auto slot = object.id + j;
            const auto id = claim(slot);
            const auto& name = type(id).name;
            const auto& data = trace.instances.at(id);
            if (name == "via.GameObject" || name == "via.Folder")
                throw std::invalid_argument("Node in component slot.");
            Component component{slot, id, name, std::nullopt};
            if (name == "via.Transform")
            {
                if (node.transform) throw std::invalid_argument("Duplicate transform.");
                auto& t = node.transform.emplace();
                t.position = vector_value<3>(data, 0);
                t.rotation = vector_value<4>(data, 1);
                t.scale = vector_value<3>(data, 2);
                t.parent_joint = scalar<std::string>(data, 3);
                t.same_joints = scalar<bool>(data, 4);
                t.absolute_scaling = scalar<bool>(data, 5);
            }
            else if (name == "via.Camera")
            {
                component.camera = Camera{scalar<float>(data, 0), scalar<float>(data, 1),
                    scalar<float>(data, 2), scalar<bool>(data, 3), scalar<float>(data, 4)};
            }
            node.components.push_back(std::move(component));
        }
    }
    // Preserve repeated references and array positions, including unowned
    // helper instances. A null reference is not an edge.
    for (std::size_t i = 1; i < trace.instances.size(); ++i)
    {
        const auto& fields = trace.instances[i].fields;
        if (fields.empty()) continue;
        const auto& descriptors = type(i).fields;
        for (std::size_t j = 0; j < fields.size(); ++j)
        {
            const auto& values = fields[j].values;
            for (std::size_t n = 0; n < values.size(); ++n)
            {
                const auto& v = values[n].value;
                if (const auto* ref = std::get_if<InstanceReference>(&v); ref && ref->index)
                    graph.references.push_back({{i,j,n}, *ref, trace.instances.at(ref->index).external_row});
                if (descriptors.at(j).kind == rsz::schema::FieldKind::Resource)
                {
                    const auto& path = std::get<std::string>(v);
                    if (!path.empty()) graph.resources.push_back({{i,j,n}, path});
                }
            }
        }
    }
    graph.update_transforms();
    return graph;
}
} // namespace reclone::scene
