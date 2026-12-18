#include "reclone/scene/scene_graph.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

using namespace reclone::scene;

namespace
{
void check(bool ok)
{
    if (!ok) throw std::runtime_error("Scene graph regression.");
}

SceneNode object(int slot, int parent)
{
    SceneNode n;
    n.slot = slot;
    n.parent = parent;
    n.guid.emplace();
    n.transform.emplace();
    return n;
}

void rejects(SceneGraph graph)
{
    try { graph.update_transforms(); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("Expected invalid scene graph.");
}
} // namespace

int main()
{
    SceneGraph graph;
    // Out-of-order nodes and sparse slots. Parent rotates +90 degrees about Z.
    graph.nodes = {object(8, 3), object(3, -1), object(12, 8)};
    auto& child = *graph.nodes[0].transform;
    auto& parent = *graph.nodes[1].transform;
    auto& leaf = *graph.nodes[2].transform;
    child.position = {1, 0, 0};
    parent.rotation = {0, 0, 1, 1};
    parent.position = {10, 2, 0};
    parent.scale = {2, 3, 4};
    graph.update_transforms();
    check(graph.roots == std::vector<std::int32_t>{3});
    check(graph.nodes[1].children == std::vector<std::int32_t>{8});
    check(child.world && (*child.world)[12] == 10 && (*child.world)[13] == 4);
    check(leaf.world == child.world);
    parent.position[0] = 15;
    graph.update_transforms();
    check((*leaf.world)[12] == 15 && graph.nodes[1].children.size() == 1);

    child.parent_joint = "hand";
    graph.update_transforms();
    check(!child.world && child.unresolved == "joint-binding");
    check(!leaf.world && leaf.unresolved == "parent-transform");
    child.parent_joint.clear();
    child.absolute_scaling = true;
    graph.update_transforms();
    check(!child.world && child.unresolved == "absolute-scaling");
    child.absolute_scaling = false;
    graph.update_transforms();
    check(child.world && child.unresolved.empty());

    graph.nodes[1].parent = 12;
    rejects(graph);
    graph.nodes[1].parent = 9;
    rejects(graph);
    graph.nodes[1].parent = -1;
    parent.position[0] = std::numeric_limits<float>::infinity();
    rejects(graph);
    parent.position[0] = 0;
    parent.rotation = {};
    rejects(graph);

    SceneGraph deep;
    for (int i = 9999; i >= 0; --i) deep.nodes.push_back(object(i, i-1));
    deep.update_transforms();
    check(deep.nodes.front().transform->world.has_value());
}
