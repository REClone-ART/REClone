#include "scene_field_report.hpp"
#include "reclone/scene/scene_graph.hpp"

#include <nlohmann/json.hpp>
#include <span>
#include <string>
#include <type_traits>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;
using Registry = rsz::schema::SchemaRegistry;

std::string bytes_hex(std::span<const std::uint8_t> bytes)
{
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(2 * bytes.size());
    for (const auto b : bytes)
    {
        result += digits[b >> 4];
        result += digits[b & 15];
    }
    return result;
}

std::string guid(const scene::Identifier& id)
{
    // The first three groups are little-endian. Keep raw_hex in file order.
    const auto text = bytes_hex(id);
    return text.substr(6, 2) + text.substr(4, 2) + text.substr(2, 2) + text.substr(0, 2) + "-" +
           text.substr(10, 2) + text.substr(8, 2) + "-" + text.substr(14, 2) + text.substr(12, 2) +
           "-" + text.substr(16, 4) + "-" + text.substr(20);
}

const char* relation(const scene::InstanceReference& ref)
{
    using R = rsz::schema::DeclaredRelation;
    if (!ref.index) return "null";
    switch (ref.relation)
    {
    case R::Exact: return "exact";
    case R::Derived: return "derived";
    case R::NoDeclaredPath: return "no-declared-path";
    case R::Cycle: return "cycle";
    default: return "unresolved";
    }
}

Json graph_report(const scene::SceneGraph& graph)
{
    Json out = {{"roots", graph.roots}, {"nodes", Json::array()}, {"references", Json::array()},
                {"resources", Json::array()}, {"matrix_order", "row-vector S*R*T"}};
    for (const auto& node : graph.nodes)
    {
        Json row = {{"slot", node.slot}, {"instance", node.instance},
                    {"kind", node.guid ? "object" : "folder"}, {"name", node.name},
                    {"update", node.update}, {"draw", node.draw},
                    {"parent", node.parent}, {"children", node.children}, {"components", Json::array()}};
        if (node.guid)
        {
            row["guid"] = guid(*node.guid);
            row["prefab"] = node.prefab;
            row["time_scale"] = node.time_scale;
        }
        for (const auto& c : node.components)
        {
            Json component = {{"slot", c.slot}, {"instance", c.instance}, {"type", c.type}};
            if (c.camera)
            {
                const auto& camera = *c.camera;
                component["camera"] = {{"fov", camera.fov}, {"near", camera.near_plane},
                    {"far", camera.far_plane}, {"vertical", camera.vertical}, {"aspect", camera.aspect}};
            }
            row["components"].push_back(std::move(component));
        }
        if (node.transform)
        {
            const auto& t = *node.transform;
            row["transform"] = {{"position", t.position}, {"rotation", t.rotation}, {"scale", t.scale},
                {"parent_joint", t.parent_joint}, {"same_joints", t.same_joints},
                {"absolute_scaling", t.absolute_scaling}, {"local", t.local},
                {"world", t.world ? Json(*t.world) : Json(nullptr)}};
            if (!t.world) row["transform"]["unresolved"] = t.unresolved;
        }
        out["nodes"].push_back(std::move(row));
    }
    auto location = [](const scene::FieldLocation& f) -> Json {
        return {{"instance", f.instance}, {"ordinal", f.ordinal}, {"element", f.element}};
    };
    for (const auto& ref : graph.references)
    {
        auto row = location(ref.source);
        row["target"] = ref.target.index;
        row["relation"] = relation(ref.target);
        if (ref.external_row) row["external_row"] = *ref.external_row;
        out["references"].push_back(std::move(row));
    }
    for (const auto& resource : graph.resources)
    {
        auto row = location(resource.source);
        row["path"] = resource.path;
        out["resources"].push_back(std::move(row));
    }
    return out;
}

class Reporter
{
public:
    Reporter(const scene::Re3Scene& doc, const scene::SceneFieldTrace& trace,
             const Registry& registry)
        : doc_(doc), trace_(trace), registry_(registry) {}

    void populate(Json& rsz) const
    {
        rsz["field_trace"] = {
            {"alignment_origin", "file"}, {"consumed_bytes", trace_.consumed_bytes},
            {"gap_bytes", trace_.gap_bytes}, {"field_count", trace_.field_count},
            {"value_count", trace_.value_count}, {"opaque_count", trace_.opaque_count}
        };
        auto& instances = rsz.at("instances");
        for (std::size_t i = 0; i < trace_.instances.size(); ++i)
        {
            auto& row = instances.at(i);
            const auto& instance = trace_.instances[i];
            auto& fields = row["fields"] = Json::array();
            if (instance.external_row)
            {
                row["external_row"] = *instance.external_row;
            }
            if (instance.fields.empty()) continue;
            const auto& descriptors = type(i).fields;
            for (std::size_t j = 0; j < instance.fields.size(); ++j)
            {
                const auto& field = instance.fields[j];
                const auto& f = descriptors.at(j);
                Json entry = {{"ordinal", j}, {"name", f.name}, {"type", f.type_name},
                              {"original_type", f.original_type_name}, {"array", f.is_array},
                              {"alignment", f.alignment}, {"declared_size", f.size}};
                if (field.count)
                {
                    span(entry, *field.count);
                    entry["count"] = field.values.size();
                    entry["count_alignment"] = 4;
                    auto& elements = entry["elements"] = Json::array();
                    for (std::size_t n = 0; n < field.values.size(); ++n)
                    {
                        Json element = {{"index", n}};
                        value(element, field.values[n]);
                        elements.push_back(std::move(element));
                    }
                }
                else
                {
                    value(entry, field.values.front());
                }
                fields.push_back(std::move(entry));
            }
        }
        rsz["fields_decoded"] = true;
    }

private:
    const scene::Re3Scene& doc_;
    const scene::SceneFieldTrace& trace_;
    const Registry& registry_;

    const rsz::schema::ClassDefinition& type(std::size_t index) const
    {
        return *registry_.find_by_id(*doc_.rsz.instances.at(index).type_id);
    }

    void span(Json& item, const scene::FieldSpan& bytes) const
    {
        const auto data = std::span(doc_.rsz.data);
        const auto relative = *doc_.rsz.header.data_offset + bytes.offset;
        item["payload_offset"] = bytes.offset;
        item["rsz_offset"] = relative;
        item["file_offset"] = doc_.rsz_offset() + relative;
        item["size"] = bytes.size;
        item["raw_hex"] = bytes_hex(data.subspan(bytes.offset, bytes.size));
        item["gap_hex"] = bytes_hex(data.subspan(bytes.offset - bytes.gap, bytes.gap));
    }

    void value(Json& item, const scene::FieldValue& field) const
    {
        span(item, field.span);
        std::visit([&](const auto& v) {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, scene::InstanceReference>)
            {
                item["value"] = v.index;
                auto& ref = item["reference"];
                ref["relation"] = relation(v);
                if (v.index)
                {
                    ref["target_class"] = type(v.index).name;
                    const auto external = trace_.instances[v.index].external_row;
                    if (external) ref["external_row"] = *external;
                }
            }
            else if constexpr (std::is_same_v<T, scene::Identifier>)
            {
                item["value"] = guid(v);
            }
            else if constexpr (std::is_same_v<T, std::monostate>)
            {
                item["opaque"] = true;
            }
            else
            {
                item["value"] = v;
            }
        }, field.value);
    }
};
} // namespace

void add_scene_fields(Json& report, const scene::Re3Scene& doc, const Registry& registry,
                      bool fields, bool graph)
{
    const auto result = scene::decode_re3_fields(doc, registry);
    if (const auto* error = std::get_if<scene::FieldError>(&result))
    {
        const auto relative = *doc.rsz.header.data_offset + error->payload_offset;
        Json reason = {{"section", "fields"}, {"code", error->code}, {"message", error->message},
                       {"payload_offset", error->payload_offset}, {"rsz_offset", relative},
                       {"file_offset", doc.rsz_offset() + relative}};
        if (error->instance)
        {
            const auto index = *error->instance;
            reason["instance"] = index;
            if (index && index < doc.rsz.instances.size())
            {
                const auto* cls = registry.find_by_id(*doc.rsz.instances[index].type_id);
                if (cls)
                {
                    reason["class"] = cls->name;
                    if (error->ordinal && *error->ordinal < cls->fields.size())
                    {
                        const auto& field = cls->fields[*error->ordinal];
                        reason["name"] = field.name;
                        reason["type"] = field.type_name;
                    }
                }
            }
        }
        if (error->ordinal) reason["ordinal"] = *error->ordinal;
        if (error->element) reason["element"] = *error->element;
        report = {{"error", std::move(reason)}};
        return;
    }
    const auto& trace = std::get<scene::SceneFieldTrace>(result);
    if (graph)
    {
        try
        {
            report["graph"] = graph_report(scene::build_re3_graph(doc, trace, registry));
            report.at("rsz")["fields_decoded"] = true;
        }
        catch (const std::exception& e)
        {
            report = {{"error", {{"section", "graph"}, {"code", "invalid-graph"}, {"message", e.what()}}}};
            return;
        }
    }
    if (fields) Reporter(doc, trace, registry).populate(report.at("rsz"));
}
} // namespace reclone::cli
