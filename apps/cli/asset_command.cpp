#include "reclone/animation/joint_remap.hpp"
#include "reclone/animation/character.hpp"
#include "reclone/render/software_renderer.hpp"
#include "asset_io.hpp"
#include "asset_tables.hpp"
#include "tex_summary.hpp"
#include "reclone/render/re3_rt_material_textures.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/animation/mot78.hpp"
#include "reclone/animation/mot492.hpp"
#include "asset_command.hpp"
#include "offline_data.hpp"
#include "game_resources.hpp"
#include "reclone/render/legacy_skeleton.hpp"
#include "reclone/resource/chain.hpp"
#include "reclone/resource/legacy_directories.hpp"
#include "reclone/resource/re3_rt_motion.hpp"
#include "reclone/resource/re3_rt_mmtr.hpp"
#include "reclone/render/re2_material_textures.hpp"
#include "reclone/render/re2_static_model.hpp"
#include "reclone/render/mdf2.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace reclone::cli
{
namespace
{
using Json = nlohmann::json;

std::vector<std::uint8_t> input(const std::filesystem::path& path, std::string_view suffix,
                                std::size_t limit)
{
    if (!path.filename().string().ends_with(suffix) ||
        !std::filesystem::is_regular_file(std::filesystem::symlink_status(path)))
        throw std::runtime_error("Expected a regular file ending in " + std::string(suffix));
    return user_io::read_file(path, limit);
}

Json attribute_summary(const render::Re2StaticModel& model)
{
    const auto& vertices = model.attributes;
    auto bounds = [&](auto channel) {
        auto minimum = vertices.front().*channel;
        auto maximum = minimum;
        for (const auto& vertex : vertices)
        {
            const auto& uv = vertex.*channel;
            for (std::size_t axis = 0; axis < uv.size(); ++axis)
            {
                minimum[axis] = std::min(minimum[axis], uv[axis]);
                maximum[axis] = std::max(maximum[axis], uv[axis]);
            }
        }
        return Json{{"minimum", minimum}, {"maximum", maximum}};
    };
    std::size_t positive = 0, negative = 0;
    for (const auto& vertex : vertices)
    {
        if (vertex.handedness() > 0) ++positive;
        if (vertex.handedness() < 0) ++negative;
    }
    Json result = {{"count", vertices.size()}, {"direction_encoding", "snorm8"},
            {"handedness", {{"positive", positive}, {"negative", negative},
                            {"zero", vertices.size() - positive - negative}}},
            {"uv0", bounds(&render::StaticVertexAttributes::uv0)}};
    if (model.has_uv1) result["uv1"] = bounds(&render::StaticVertexAttributes::uv1);
    return result;
}

void report_materials(Json& result, std::span<const render::StaticMaterial> rows,
                      const render::Mdf2Inspection* inspection = nullptr)
{
    const auto profile = result.at("profile").get<std::string>();
    const auto* route = resource::find_mdf2_route(profile);
    const bool candidates = inspection && !inspection->key_candidates.empty();
    Json materials = Json::array();
    std::set<std::string> paths;
    for (const auto& material : rows)
    {
        if (!candidates)
        {
            paths.insert(material.master);
            for (const auto& item : material.textures) paths.insert(item.second);
        }
        materials.push_back({{"mdf_index", material.mdf_index}, {"name", material.name},
                             {"master", material.master}, {"textures", material.textures},
                             {"properties", material.parameters}});
        // The legacy summary and mesh reports predate the raw layout fields.
        if (route && (inspection || !route->legacy_static()))
        {
            auto& row = materials.back();
            row["name_hash"] = material.name_hash;
            row["shader_type"] = material.shader_type;
            row["flags"] = material.flags;
        }
    }
    // Dictionary membership is independent of files in an optional local mount.
    if (candidates)
    {
        result["key_candidates"] = inspection->key_candidates;
        for (const auto& entry : inspection->key_candidates)
            paths.insert(entry.second.begin(), entry.second.end());
    }
    const auto dictionary = route ? std::string(route->dictionary) : profile;
    result["materials"] = std::move(materials);
    result["listed"] = dictionary.empty() ? Json(nullptr) : listed_paths(dictionary, paths);
}

Json material_profiles()
{
    auto profiles = Json::array();
    const auto append = [&](const resource::Mdf2Route& route) {
        profiles.push_back({{"profile", route.name}, {"game", route.game}, {"suffix", route.suffix},
                            {"row_size", route.row_size}, {"inspection_only", route.inspection_only()},
                            {"dictionary", route.dictionary.empty() ? Json(nullptr) : Json(route.dictionary)}});
    };
    for (const auto& route : resource::mdf2_routes) append(route);
    for (const auto& route : resource::packed_mdf2_routes) append(route);
    return {{"layout_profiles", std::move(profiles)}};
}

Json material_layout(const render::Mdf2Inspection& file)
{
    const bool reasy = resource::find_mdf2_route(file.profile)->packed();
    const bool locks = reasy && file.suffix >= 13;
    // Keep existing reports byte-for-byte compatible.
    const bool has_gpbf = std::ranges::any_of(file.rows, [](const auto& row) { return !row.gpbf.empty(); });
    Json rows = Json::array();
    for (const auto& material : file.materials)
    {
        const auto& row = file.rows.at(material.mdf_index);
        Json textures = Json::array();
        for (const auto& slot : row.textures)
        {
            textures.push_back({{"offset", slot.offset}, {"name_offset", slot.name_offset},
                {"name", slot.name}, {"hashes", slot.hashes}, {"path_offset", slot.path_offset},
                {"path", slot.path}, {"key", material.textures.at(slot.name)}});
            if (locks) textures.back()["locked"] = slot.locked;
        }
        Json properties = Json::array();
        for (const auto& field : row.properties)
        {
            Json bits = Json::array();
            for (float value : material.parameters.at(field.name))
                bits.push_back(std::bit_cast<std::uint32_t>(value));
            properties.push_back({{"offset", field.offset}, {"name_offset", field.name_offset},
                {"name", field.name}, {"hashes", field.hashes}, {"relative_offset", field.relative_offset},
                {"value_offset", row.value_offset + field.relative_offset}, {"component_bits", std::move(bits)}});
            if (locks) properties.back()["component_locked"] = field.component_locked;
        }
        rows.push_back({{"mdf_index", material.mdf_index}, {"offset", row.offset},
            {"name_offset", row.name_offset}, {"master_offset", row.master_offset},
            {"master_path", row.master_path}, {"texture_table", row.texture_table},
            {"property_table", row.property_table},
            {"value_offset", row.value_offset}, {"value_size", row.value_size},
            {"textures", std::move(textures)}, {"properties", std::move(properties)}});
        if (file.suffix >= 19) rows.back()["gpbf_offset"] = row.gpbf_offset;
        if (row.re7_unknown) rows.back()["re7_unknown"] = *row.re7_unknown;
        if (row.flags2) rows.back()["flags2"] = *row.flags2;
        if (row.parameter_value_count) rows.back()["parameter_value_count"] = *row.parameter_value_count;
        if (const auto& shader = row.shader_fields())
        {
            rows.back()["bake_count"] = shader->bake_count;
            rows.back()["flags_b"] = shader->flags_b;
            rows.back()["shader_lods"] = shader->shader_lods;
            rows.back()["lod_redirect"] = shader->lod_redirect;
            if (reasy)
            {
                Json redirects = Json::array();
                for (const auto& lod : shader->lod_redirects)
                    redirects.push_back({{"offset", lod.offset},
                        {"texture_indices_offset", lod.texture_indices_offset},
                        {"gpbf_indices_offset", lod.gpbf_indices_offset},
                        {"texture_indices", lod.texture_indices}, {"gpbf_indices", lod.gpbf_indices}});
                rows.back()["lod_redirects"] = std::move(redirects);
            }
        }
        if (has_gpbf || (file.suffix >= 19 && reasy) || row.sf6)
        {
            Json records = Json::array();
            for (const auto& pair : row.gpbf)
                records.push_back({{"offset", pair.offset}, {"name_offset", pair.name_offset},
                    {"name", pair.name}, {"hashes", pair.hashes}, {"path_offset", pair.path_offset},
                    {"path", pair.path}, {"words", pair.words}});
            rows.back()["gpbf_counts"] = row.gpbf_counts;
            rows.back()["gpbf"] = std::move(records);
        }
    }
    return {{"suffix", file.suffix}, {"revision", file.revision}, {"size", file.size}, {"rows", std::move(rows)}};
}

Json draw_ranges(std::span<const render::StaticDraw> ranges)
{
    Json draws = Json::array();
    for (const auto& draw : ranges)
        draws.push_back({{"group", draw.group}, {"material_slot", draw.material_slot},
                         {"first_index", draw.first_index}, {"index_count", draw.index_count},
                         {"base_vertex", draw.base_vertex}, {"vertex_count", draw.vertex_count}});

    return draws;
}

Json report(const render::Re2StaticModel& model, std::optional<std::size_t> index, std::string_view profile)
{
    Json result = {{"profile", profile}, {"uv_sets", model.has_uv1 ? 2 : 1},
                   {"vertices", model.positions.size()},
                   {"triangles", model.indices.size() / 3}, {"minimum", model.minimum},
                   {"maximum", model.maximum}, {"attributes", attribute_summary(model)}};
    if (index)
    {
        if (*index >= model.attributes.size()) throw std::runtime_error("Vertex index outside mesh.");
        const auto& v = model.attributes[*index];
        result["vertex"] = {{"index", *index}, {"position", model.positions[*index]},
                            {"normal", v.normal}, {"tangent", v.tangent}, {"handedness", v.handedness()},
                            {"packed_normal", v.packed_normal}, {"packed_tangent", v.packed_tangent},
                            {"uv0", v.uv0}};
        if (model.has_uv1) result["vertex"]["uv1"] = v.uv1;
    }

    result["draws"] = draw_ranges(model.draws);
    report_materials(result, model.materials);
    return result;
}

void bind_textures(Json& result, std::span<const render::StaticMaterial> materials,
                   const std::filesystem::path& root)
{
    resource::Options options;
    options.root = resource::PathRoot::X64;
    options.max_bytes = 32u << 20;
    options.cache_bytes = 0;
    resource::Catalog catalog({{resource::Source::X64, root}}, options);
    const auto bound = render::load_re2_material_textures(materials, catalog);
    for (std::size_t i = 0; i < bound.material_slots.size(); ++i)
        result["materials"][i]["texture_bindings"] = bound.material_slots[i];
    Json textures = Json::array();
    for (const auto& entry : bound.textures)
    {
        auto row = texture_summary(entry.texture, !entry.streaming_key.empty());
        row["key"] = entry.key;
        if (!entry.streaming_key.empty()) row["streaming_key"] = entry.streaming_key;
        textures.push_back(std::move(row));
    }
    result["decoded_textures"] = std::move(textures);
}

void bind_rt_textures(Json& result, std::span<const render::StaticMaterial> materials,
                      const std::filesystem::path& stm)
{
    resource::Options options;
    options.max_bytes = 128u << 20;
    options.cache_bytes = 0;
    resource::Catalog catalog({{resource::Source::Stm, stm}}, options);
    const auto& tables = asset_catalog();
    const auto layouts = read_offline_table(offline_root(), tables.at("shared").at("rtex.layouts"), tables);
    const auto bound = render::load_re3_rt_material_textures(materials, catalog, layouts);
    for (std::size_t i = 0; i < bound.material_slots.size(); ++i)
        result["materials"][i]["texture_bindings"] = bound.material_slots[i];

    Json resources = Json::array(), missing = Json::array();
    std::size_t remaining = 256u << 20;
    for (const auto& entry : bound.resources)
    {
        Json row;
        if (const auto* doc = std::get_if<render::TexDocument>(&entry.data))
        {
            // Digest the first plane once per unique key, independent of slot count.
            const auto pixel_size = doc->format == 10 || doc->format == 95 ? 16u : 4u;
            const auto bytes = std::size_t{doc->width} * doc->height * pixel_size;
            if (bytes > remaining) throw std::runtime_error("RT material pixel budget exceeded.");
            remaining -= bytes;
            row = tex_summary(*doc);
            row["status"] = entry.streaming_key.empty() ? "resident" : "streaming";
            if (!entry.streaming_key.empty())
            {
                row["streaming_key"] = entry.streaming_key;
                row["shared_levels"] = entry.shared_levels;
            }
            add_slice_digest(row, render::decode_tex_slice(*doc));
        }
        else if (const auto* header = std::get_if<resource::AssetHeader>(&entry.data))
        {
            row = {{"status", "descriptor"}, {"version", header->match.version}};
            for (const auto& field : header->fields)
            {
                if (field.type == "f32")
                    row["fields"][field.name] = std::bit_cast<float>(std::uint32_t(field.bits));
                else
                    row["fields"][field.name] = field.bits;
            }
        }
        else
        {
            row["status"] = "missing";
            missing.push_back(entry.key);
        }
        row["key"] = entry.key;
        row["kind"] = entry.key.ends_with(".rtex.5") ? "rtex" : "tex";
        resources.push_back(std::move(row));
    }
    result["texture_resources"] = std::move(resources);
    result["missing_textures"] = std::move(missing);
}

void describe_chain(const resource::ChainDirectory& d, Json& result, std::vector<std::string>& joints)
{
    result["header_bytes_94_103"] = d.header_bytes_94_103;
    result["wind_count"] = d.wind_count;
    result["link_node_counts"] = d.link_node_counts;
    result["settings"] = Json::array();
    for (const auto& s : d.settings)
        result["settings"].push_back({{"id", s.id},
            {"filter_path", s.filter_path ? Json(*s.filter_path) : Json(nullptr)}});
    result["collisions"] = Json::array();
    for (const auto& c : d.collisions)
        result["collisions"].push_back({
            {"position", c.position}, {"pair_position", c.pair_position},
            {"joint_hash", user_io::hex(c.joint_hash, 8)}, {"pair_joint_hash", user_io::hex(c.pair_joint_hash, 8)},
            {"radius", c.radius}, {"lerp", c.lerp}, {"shape", c.shape}, {"filter_flags", c.filter_flags}});
    result["groups"] = Json::array();
    for (const auto& group : d.groups)
    {
        joints.push_back(group.terminal_name);
        auto nodes = Json::array();
        for (const auto& node : group.nodes)
            nodes.push_back({{"collision_radius", node.collision_radius},
                             {"constraint_joint_hash", user_io::hex(node.constraint_joint_hash, 8)},
                             {"angle_mode", node.angle_mode}, {"collision_shape", node.collision_shape}});
        result["groups"].push_back({{"terminal_name", group.terminal_name},
                                    {"terminal_hash", user_io::hex(group.terminal_hash, 8)},
                                    {"setting_id", group.setting_id}, {"nodes", std::move(nodes)}});
    }
}

Json inspect_rt_motion(const std::filesystem::path& path, const std::optional<std::filesystem::path>& mesh)
{
    const bool list = path.filename().string().ends_with(".motlist.524");
    if (list && mesh) throw std::runtime_error("RT mesh comparison requires a standalone MOT.492.");
    const auto data = input(path, list ? ".motlist.524" : ".mot.492", 128u << 20);
    const auto bytes = std::as_bytes(std::span(data));
    if (core::BinaryReader(bytes).read_u32() != (list ? 524u : 492u))
        throw std::runtime_error("RT motion suffix mismatch.");
    const auto directory = resource::read_re3_rt_motion_directory(bytes);
    Json result = {{"profile", "re3-rt"}, {"evidence", "directory"}, {"motions", Json::array()}};
    for (const auto& m : directory.motions)
    {
        auto sequences = Json::array();
        for (const auto& sequence : m.sequences)
            sequences.push_back({{"clip_version", 43}, {"clip_offset", sequence.clip_offset},
                                 {"track_ids", sequence.track_ids}});
        result["motions"].push_back({{"offset", m.offset}, {"name", m.name}, {"frames", m.frames},
            {"fps", m.fps}, {"bones", m.bone_count}, {"clips", m.clips.size()}, {"tracks", m.track_count},
            {"sequences", std::move(sequences)},
            {"skeleton", m.bones.empty() ? "unresolved" : "local"}});
        if (list)
        {
            auto& row = result["motions"].back();
            row["binding"] = resource::skeleton_status_name(m.binding);
            if (m.binding == resource::RtSkeletonStatus::shared) row["skeleton"] = "shared";
            row["first_slot"] = m.first_slot.value();
            if (m.owner_index)
            {
                row["owner_index"] = *m.owner_index;
                row["owner_slot"] = directory.motions.at(*m.owner_index).first_slot.value();
            }
        }
    }
    if (list)
    {
        using Kind = resource::RtMotionSlot::Kind;
        result["list_name"] = directory.list_name;
        result["base_list_path"] = directory.base_list_path;
        result["slots"] = Json::array();
        std::size_t empty = 0, trees = 0;
        for (const auto& slot : directory.slots)
        {
            empty += slot.kind == Kind::empty;
            trees += slot.kind == Kind::tree;
            Json row = {{"offset", slot.offset}, {"number", slot.number}, {"switch", slot.switch_id},
                        {"kind", slot.kind == Kind::empty ? "empty" : slot.kind == Kind::tree ? "tree" : "motion"}};
            if (slot.motion_index) row["motion_index"] = *slot.motion_index;
            result["slots"].push_back(std::move(row));
        }
        result["empty_slots"] = empty;
        result["tree_slots"] = trees;
        return result;
    }

    const auto& motion = directory.motions.front();
    auto& summary = result["motions"][0];
    for (const auto& bone : motion.bones)
    {
        summary["bone_names"].push_back(bone.name);
        summary["bone_parents"].push_back(bone.parent);
    }
    for (const auto& clip : motion.clips) summary["animated_joints"].push_back(clip.joint);
    if (mesh)
    {
        const auto raw = input(*mesh, ".mesh.2109108288", 128u << 20);
        const auto model = render::read_skinned_model(std::as_bytes(std::span(raw)), 2109108288u);
        std::map<std::string, std::string> parents;
        for (const auto& bone : model.bones)
        {
            const auto parent = bone.parent < 0 ? std::string{} : model.bones.at(bone.parent).name;
            if (!parents.emplace(bone.name, parent).second) throw std::runtime_error("Ambiguous RT mesh bone.");
        }
        Json missing = Json::array(), mismatch = Json::array(), animated = Json::array();
        for (const auto& bone : motion.bones)
        {
            const auto it = parents.find(bone.name);
            if (it == parents.end()) missing.push_back(bone.name);
            else if (it->second != (bone.parent < 0 ? std::string{} : motion.bones.at(bone.parent).name))
                mismatch.push_back(bone.name);
        }
        for (const auto& clip : motion.clips)
            if (!parents.contains(motion.bones[clip.joint].name)) animated.push_back(motion.bones[clip.joint].name);
        result["matched_names"] = motion.bones.size() - missing.size();
        result["unmatched_names"] = std::move(missing);
        result["parent_mismatches"] = std::move(mismatch);
        result["matched_animated_names"] = motion.clips.size() - animated.size();
        result["unmatched_animated_names"] = std::move(animated);
    }
    return result;
}

Json inspect_rt_mmtr(const std::filesystem::path& path)
{
    const auto bytes = input(path, ".mmtr.2109101635", 32u << 20);
    const auto master = resource::read_re3_rt_mmtr(std::as_bytes(std::span(bytes)));
    using Kind = resource::RtShaderPayload::Kind;
    Json payloads = Json::array(), tables = Json::array(), rows = Json::array();
    std::size_t dxbc = 0, spirv = 0, signatures = 0, references = 0;
    for (const auto& item : master.payloads)
    {
        Json row{{"offset", item.offset}, {"size", item.size}};
        switch (item.kind)
        {
        case Kind::dxbc:
            ++dxbc;
            row["kind"] = "dxbc";
            row["chunks"] = item.chunks;
            break;
        case Kind::spirv:
            ++spirv;
            row["kind"] = "spirv";
            row["execution_model"] = item.execution_model.value();
            row["entry_point"] = item.entry_point;
            row["instructions"] = item.instructions;
            break;
        case Kind::signature:
            ++signatures;
            row["kind"] = "signature";
            break;
        }
        payloads.push_back(std::move(row));
    }
    for (const auto& group : master.tables)
    {
        Json entries = Json::array();
        for (const auto& entry : group.entries)
            entries.push_back({{"name", entry.name}, {"name_hash", user_io::hex(entry.name_hash, 8)}});
        tables.push_back({{"offset", group.offset}, {"stride", group.stride}, {"entries", std::move(entries)}});
    }
    for (const auto& target : master.targets)
    {
        Json programs = Json::array();
        for (const auto& row : target)
        {
            for (const auto& id : row.payloads) references += id.has_value();
            programs.push_back({{"payloads", row.payloads}, {"tables", row.tables}});
        }
        rows.push_back(std::move(programs));
    }
    return {{"profile", "re3-rt"}, {"evidence", "directory"}, {"targets", master.targets.size()},
            {"programs", master.programs}, {"data_offset", master.data_offset},
            {"payload_slots", {"signature", "vertex", "hull", "domain", "geometry", "pixel", "compute"}},
            {"resource_roles", {"constant_buffer", "sampler", "shader_resource", "unordered_access", "optional_resource"}},
            {"ranges", {{"dxbc", dxbc}, {"spirv", spirv}, {"signature", signatures}}},
            {"references", references}, {"payloads", std::move(payloads)},
            {"tables", std::move(tables)}, {"rows", std::move(rows)}};
}

Json inspect_directory(const std::filesystem::path& path, std::string_view profile,
                       const std::optional<std::filesystem::path>& mesh)
{
    if (profile == "re3-rt" && path.filename().string().ends_with(".mmtr.2109101635"))
    {
        if (mesh) throw std::runtime_error("MMTR inspection does not accept a mesh.");
        return inspect_rt_mmtr(path);
    }
    if (profile == "re3-rt") return inspect_rt_motion(path, mesh);
    const bool re2 = profile == "re2-legacy";
    if (!re2 && profile != "re3-legacy") throw std::runtime_error("Expected re2-legacy, re3-legacy or re3-rt.");
    const auto name = path.filename().string();
    const auto effect = re2 ? ".efx.1769669" : ".efx.2228526";
    const auto master = re2 ? ".mmtr.1808160001" : ".mmtr.1905100741";
    Json result = {{"profile", profile}, {"evidence", "directory"}};
    std::vector<std::string> joints;
    std::optional<resource::ChainDirectory> chain;
    if (re2 && name.ends_with(".chain.21"))
    {
        const auto data = input(path, ".chain.21", 16u << 20);
        chain = resource::read_re2_chain_directory(std::as_bytes(std::span(data)));
        describe_chain(*chain, result, joints);
    }
    else if (re2 && name.ends_with(".jcns.11"))
    {
        const auto data = input(path, ".jcns.11", 16u << 20);
        const auto d = resource::read_re2_joint_directory(std::as_bytes(std::span(data)));
        result["inputs"] = d.inputs;
        result["outputs"] = d.outputs;
        result["cone_drivers"] = d.cone_drivers;
        result["joint_drivers"] = d.joint_drivers;
        result["joints"] = d.joints;
        joints = d.joints;
    }
    else if (name.ends_with(effect))
    {
        const auto data = input(path, effect, 64u << 20);
        const auto d = resource::read_effect_directory(std::as_bytes(std::span(data)), re2 ? 1769669 : 2228526);
        result["entries"] = d.entries;
        result["actions"] = d.actions;
        result["field_names"] = d.field_names;
        result["field_textures"] = d.field_textures;
        result["bone_count"] = d.bone_count;
        result["payload_offset"] = d.payload_offset;
    }
    else if (name.ends_with(master))
    {
        const auto data = input(path, master, 64u << 20);
        const auto d = resource::read_master_material_directory(std::as_bytes(std::span(data)));
        result["targets"] = d.targets;
        result["programs"] = d.programs;
        result["data_offset"] = d.data_offset;
    }
    else
    {
        if (re2) throw std::runtime_error("Unsupported RE2 directory.");
        const auto suffix = name.ends_with(".motlist.99") ? ".motlist.99" :
                            name.ends_with(".motbank.3") ? ".motbank.3" : ".mot.78";
        const auto data = input(path, suffix, 128u << 20);
        const auto version = name.ends_with(".motlist.99") ? 99 : name.ends_with(".motbank.3") ? 3 : 78;
        if (data.empty() || data.front() != version) throw std::runtime_error("Motion suffix mismatch.");
        const auto d = resource::read_re3_motion_directory(std::as_bytes(std::span(data)));
        if (version == 78) joints = d.motions.at(0).bone_names;
        result["list_paths"] = d.list_paths;
        if (version == 3)
        {
            result["uvar_path"] = d.uvar_path ? Json(*d.uvar_path) : Json(nullptr);
            result["jmap_path"] = d.jmap_path ? Json(*d.jmap_path) : Json(nullptr);
            result["bank_entries"] = Json::array();
            for (std::size_t i = 0; i < d.bank_fields.size(); ++i)
            {
                const auto& row = d.bank_fields[i];
                result["bank_entries"].push_back({
                    {"path", d.list_paths.at(i)}, {"bank_id", row.bank_id}, {"bank_type", row.bank_type},
                    {"bank_type_mask_bits", user_io::hex(row.bank_type_mask_bits, 16)}});
            }
        }
        result["empty_slots"] = d.empty_slots;
        result["tree_slots"] = d.tree_slots;
        result["motions"] = Json::array();
        for (const auto& m : d.motions)
            result["motions"].push_back({{"name", m.name}, {"frames", m.frames}, {"fps", m.frame_rate},
                                         {"bones", m.bones}, {"clips", m.clips}, {"tracks", m.tracks},
                                         {"bone_names", m.bone_names}});
    }
    if (mesh)
    {
        if (!chain && joints.empty())
            throw std::runtime_error("Mesh matching requires CHAIN.21, JCNS.11 or standalone MOT.78.");
        const auto bytes = input(*mesh, re2 ? ".mesh.1808312334" : ".mesh.1902042334", 128u << 20);
        const auto model = render::read_legacy_skinned_model(std::as_bytes(std::span(bytes)),
                                                             re2 ? 1808312334u : 1902042334u);
        std::set<std::string> names;
        for (const auto& bone : model.bones) names.insert(bone.name);
        Json missing = Json::array();
        for (const auto& name : joints)
            if (!names.contains(name)) missing.push_back(name);
        result["matched_names"] = joints.size() - missing.size();
        result["unmatched_names"] = std::move(missing);
        if (chain)
        {
            std::vector<std::string_view> bones;
            for (const auto& bone : model.bones) bones.push_back(bone.name);
            auto matches = Json::array();
            for (const auto& match : resource::match_chain_joints(*chain, bones))
                matches.push_back({{"hash", user_io::hex(match.hash, 8)}, {"candidates", match.candidates},
                                   {"bone_index", match.bone_index ? Json(*match.bone_index) : Json(nullptr)}});
            result["joint_hashes"] = std::move(matches);
        }
    }
    return result;
}

Json inspect_skin(const std::filesystem::path& path, std::string_view profile,
                  std::optional<std::size_t> index, const std::optional<std::filesystem::path>& material,
                  const std::optional<std::filesystem::path>& stm)
{
    const bool re2 = profile == "re2-legacy";
    const bool rt = profile == "re3-rt";
    if (!re2 && !rt && profile != "re3-legacy")
        throw std::runtime_error("Expected re2-legacy, re3-legacy or re3-rt.");
    const auto version = rt ? 2109108288u : re2 ? 1808312334u : 1902042334u;
    const auto bytes = input(path, ".mesh." + std::to_string(version), 128u << 20);
    const auto model = render::read_skinned_model(std::as_bytes(std::span(bytes)), version);
    Json bones = Json::array(), lods = Json::array();
    std::vector<render::BoneMatrix> pose;
    for (const auto& bone : model.bones)
    {
        bones.push_back({{"name", bone.name}, {"parent", bone.parent}});
        pose.push_back(bone.global);
    }
    const auto skinned = render::skin_positions(model, pose);
    float error = 0;
    for (std::size_t i = 0; i < skinned.size(); ++i)
        for (unsigned j = 0; j < 3; ++j)
            error = std::max(error, std::abs(skinned[i][j] - model.positions[i][j]));
    for (const auto& lod : model.lods)
    {
        std::size_t indices = 0;
        for (std::size_t i = 0; i < lod.draw_count; ++i)
            indices += model.draws[lod.first_draw + i].index_count;
        lods.push_back({{"first_draw", lod.first_draw}, {"draw_count", lod.draw_count},
                        {"distance", lod.distance}, {"triangles", indices / 3}});
    }
    Json result = {{"profile", profile}, {"vertices", model.positions.size()}, {"bones", std::move(bones)},
                   {"palette", model.palette}, {"material_names", model.material_names},
                   {"lods", std::move(lods)}, {"uv_sets", model.has_uv1 ? 2 : 1},
                   {"draws", model.draws.size()}, {"max_bind_error", error}};
    if (model.bounds)
    {
        const auto& bounds = *model.bounds;
        result["bounds"] = {{"minimum", bounds.model.minimum}, {"maximum", bounds.model.maximum},
                            {"center", bounds.center}, {"radius", bounds.radius},
                            {"palette_boxes", bounds.palette_boxes.size()}};
        result["draw_ranges"] = draw_ranges(model.draws);
        result["implicit_last_weight"] = model.implicit_last_weight;
        result["nonzero_eighth_weights"] = std::count_if(model.skin.begin(), model.skin.end(),
            [](const auto& skin) { return skin.weights.back() != 0; });
    }
    if (material)
    {
        const auto mdf = input(*material, ".mdf2.21", 16u << 20);
        const auto rows = render::read_re3_rt_materials(std::as_bytes(std::span(mdf)), model.material_names);
        report_materials(result, rows);
        if (stm) bind_rt_textures(result, rows, *stm);
    }
    if (index)
    {
        if (*index >= model.skin.size()) throw std::runtime_error("Vertex index outside mesh.");
        const auto& skin = model.skin[*index];
        const auto& v = model.attributes[*index];
        Json influences = Json::array();
        for (unsigned i = 0; i < 8; ++i)
            if (skin.weights[i])
                influences.push_back({{"bone", model.palette[skin.palette_indices[i]]},
                                       {"weight", skin.weights[i] / 255.f}});
        result["vertex"] = {{"index", *index}, {"position", model.positions[*index]},
                            {"normal", v.normal}, {"tangent", v.tangent}, {"handedness", v.handedness()},
                            {"uv0", v.uv0}, {"palette_indices", skin.palette_indices},
                            {"weights", skin.weights}, {"influences", std::move(influences)}};
        if (model.has_uv1) result["vertex"]["uv1"] = v.uv1;
    }
    return result;
}

constexpr const char* channel_names[]{"translation", "rotation", "scale"};

float real_value(std::string_view text)
{
    float frame{};
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, frame);
    if (parsed.ec != std::errc{} || parsed.ptr != end) throw std::runtime_error("Invalid numeric argument.");
    return frame;
}

animation::MotionSample rt_sample(const std::filesystem::path& path, float frame,
                                  std::optional<unsigned> slot, Json& source)
{
    const auto data = input(path, slot ? ".motlist.524" : ".mot.492", 128u << 20);
    const auto bytes = std::as_bytes(std::span(data));
    if (!slot) return animation::sample_mot492(bytes, frame);
    auto selected = animation::sample_motlist524(bytes, *slot, frame);
    source = {{"file", path.generic_string()}, {"slot", selected.slot},
              {"number", selected.number}, {"switch", selected.switch_id},
              {"motion_index", selected.motion_index}, {"offset", selected.motion_offset},
              {"owner_index", selected.owner_index}, {"owner_slot", selected.owner_slot},
              {"owner_offset", selected.owner_offset},
              {"binding", selected.owner_index == selected.motion_index ? "local" : "shared"}};
    return std::move(selected.sample);
}

// Triangle numbers refer to the unpadded index stream. Index values stay local
// to the corresponding draw, even when the draw starts at a nonzero vertex.
std::size_t triangle_start(const render::Re2StaticModel& model, unsigned triangle)
{
    if (triangle >= model.indices.size() / 3)
        throw std::runtime_error("Triangle outside mesh.");
    return static_cast<std::size_t>(triangle) * 3;
}

void set_triangle(std::span<const std::byte> mesh, std::span<const std::byte> mdf,
                  unsigned triangle, std::array<unsigned, 3> values, const std::filesystem::path& destination)
{
    constexpr auto profile = render::StaticProfile::Dmc5Legacy;
    const auto& layout = render::static_layout(profile);
    if (!destination.filename().string().ends_with(".mesh." + std::to_string(layout.mesh)))
        throw std::runtime_error("Expected DMC5 mesh output suffix.");
    std::vector<std::uint16_t> indices;
    {
        auto model = render::read_legacy_static_model(mesh, mdf, profile);
        const auto first = triangle_start(model, triangle);
        indices = std::move(model.indices);
        for (unsigned i = 0; i < 3; ++i)
        {
            const auto value = values[i];
            if (value > 65535) throw std::runtime_error("Expected a 16-bit local index.");
            indices[first + i] = static_cast<std::uint16_t>(value);
        }
    }
    const auto encoded = render::write_dmc5_static_indices(mesh, layout.mesh, mdf, layout.mdf, indices);
    publish_asset(destination, encoded, [&](auto file) {
        if (render::read_legacy_static_model(file, mdf, profile).indices != indices)
            throw std::runtime_error("Reopened DMC5 indices differ.");
    });
    std::cout << Json{{"profile", layout.game}, {"triangle", triangle}, {"reopened", true}}.dump(2) << '\n';
}

const render::StaticLayout* legacy_layout(std::string_view profile)
{
    using enum render::StaticProfile;
    if (profile == "re2-legacy") return &render::static_layout(Re2Legacy);
    if (profile == "re3-legacy") return &render::static_layout(Re3Legacy);
    if (profile == "dmc5") return &render::static_layout(Dmc5Legacy);
    return nullptr;
}

void set_parameter(std::span<const std::byte> source, const resource::Mdf2Route& route,
                   const std::string& material, const std::string& property, unsigned component, float value,
                   const std::filesystem::path& destination)
{
    const auto suffix = ".mdf2." + std::to_string(route.suffix);
    if (!destination.filename().string().ends_with(suffix))
        throw std::runtime_error("Expected a new output file ending in " + suffix);
    std::vector<std::byte> encoded;
    if (route.profile == resource::Mdf2Profile::Re3Rt)
        encoded = render::write_re3_rt_mdf2_parameter(source, route.suffix, material, property, component, value);
    else if (const auto* layout = legacy_layout(route.name))
        encoded = render::write_legacy_mdf2_parameter(
            source, route.suffix, layout->profile, material, property, component, value);
    else throw std::runtime_error("Unsupported material edit profile.");
    publish_asset(destination, encoded, [&](auto file) {
        const auto rows = render::read_mdf2_materials(file, route.suffix, route.profile);
        const auto row = std::ranges::find(rows, material, &render::StaticMaterial::name);
        if (row == rows.end() ||
            std::bit_cast<std::uint32_t>(row->parameters.at(property).at(component)) !=
                std::bit_cast<std::uint32_t>(value))
            throw std::runtime_error("Staged MDF parameter differs.");
    });
}

int usage()
{
    std::cerr << "Usage: reclone asset inspect MESH --material MDF "
                 "--profile <re2-legacy|re3-legacy|dmc5> [--vertex N] [--x64 DIR (RE2)] [--triangle N (DMC5)]\n"
                 "       reclone asset set-triangle MESH --material MDF --profile dmc5 --triangle N --indices I J K --output NEW_MESH\n"
                 "       reclone asset set-parameter MDF --profile <re2-legacy|re3-legacy|re3-rt|dmc5> --material NAME --property KEY --component N --value FLOAT --output NEW_MDF\n"
                 "       reclone asset constraints JCNS --mesh MESH --profile re2-legacy [--delta BONE X Y Z W]\n"
                 "       reclone asset pose MOT --mesh MESH --profile <re3-legacy|re3-rt> --frame N [--slot N] [--part MESH ...] [--vertex N]\n"
                 "       reclone asset assemble BODY --profile re2-legacy --lod N --part MESH [--part MESH ...]\n"
                 "       reclone asset render MESH --material MDF --profile re2-legacy --x64 DIR --output PNG\n"
                 "       reclone asset sample <file> --profile <re3-legacy|re3-rt> --frame <number> [--slot N]\n"
                 "       reclone asset directory <file> --profile <re2-legacy|re3-legacy> [--mesh <file>]\n"
                 "       reclone asset directory <file.mot.492|file.motlist.524> --profile re3-rt [--mesh MESH (standalone only)]\n"
                 "       reclone asset directory <file.mmtr.2109101635> --profile re3-rt\n"
                 "       reclone asset mmtr MEMBER --profile sf6-reasy\n"
                 "       reclone asset mmtr [MEMBER] --profile sf6-reasy --stm DIR --material MDF --row N\n"
                 "       reclone asset mmtrs FAMILY --profile sf6-reasy [--stm DIR [--material MDF --row N [--inspect-members | --level L --member FILE]]]\n"
                 "       reclone asset skeleton <file> --profile <re2-legacy|re3-legacy|re3-rt> [--vertex <index>] [--material <file.mdf2.21> [--stm DIR] (RT only)]\n"
                 "       reclone asset create-materials SPEC.json --profile <re2-legacy|dmc5> --output NEW.mdf2.10\n"
                 "       reclone asset create-materials SPEC.json --profile re3-legacy --output NEW.mdf2.13\n"
                 "       reclone asset materials MDF --profile re2-legacy [--layout | --x64 DIR]\n"
                 "       reclone asset materials MDF --profile <re3-legacy|dmc5> [--layout]\n"
                 "       reclone asset materials MDF --profile <re8|re2-rt|re3-rt|re7-rt|mhrise> [--layout | --stm DIR (RE3 RT)]\n"
                 "       reclone asset materials --profiles\n"
                 "       reclone asset materials MDF --profile PROFILE --layout\n";
    return 2;
}
} // namespace

int handle_asset_command(int argc, char* argv[])
{
    if (argc >= 3 && std::string_view(argv[2]) == "create-materials")
    {
        if (argc != 8 || std::string_view(argv[4]) != "--profile" || std::string_view(argv[6]) != "--output")
            return usage();
        return handle_create_materials(argv[7], argv[5], input(argv[3], ".json", 16u << 20));
    }
    if (argc >= 3 && std::string_view(argv[2]) == "mmtrs")
        return handle_mmtrs(argc, argv);
    if (argc >= 3 && std::string_view(argv[2]) == "mmtr")
        return handle_mmtr(argc, argv);
    if (argc == 4 && std::string_view(argv[2]) == "materials" && std::string_view(argv[3]) == "--profiles")
    {
        std::cout << material_profiles().dump(2) << '\n';
        return 0;
    }
    if (argc >= 3 && std::string_view(argv[2]) == "constraints")
    {
        if ((argc != 8 && argc != 14) || std::string_view(argv[4]) != "--mesh" ||
            std::string_view(argv[6]) != "--profile" || std::string_view(argv[7]) != "re2-legacy" ||
            (argc == 14 && std::string_view(argv[8]) != "--delta"))
            return usage();
        const auto source = input(argv[3], ".jcns.11", 16u << 20);
        const auto mesh = input(argv[5], ".mesh.1808312334", 128u << 20);
        const auto model = render::read_legacy_skinned_model(std::as_bytes(std::span(mesh)), 1808312334u);
        std::map<std::string, animation::Quaternion> deltas;
        if (argc == 14)
            for (unsigned i = 0; i < 4; ++i) deltas[argv[9]][i] = real_value(argv[10 + i]);
        const auto result = animation::evaluate_re2_remap(std::as_bytes(std::span(source)), model, deltas);
        constexpr const char* types[]{"translation", "rotation", "scale"};
        Json outputs = Json::array();
        for (const auto& out : result.outputs)
            outputs.push_back({{"joint", out.joint}, {"channel", types[out.element]}, {"axis", out.axis},
                               {"order", out.order}, {"value", out.value}});
        std::cout << Json{{"cones", result.cone_values}, {"outputs", outputs}, {"applied", false}}.dump(2)
                  << '\n';
        return 0;
    }
    if (argc >= 3 && std::string_view(argv[2]) == "pose")
    {
        if (argc < 10 || argc > 22 || argc % 2 || std::string_view(argv[4]) != "--mesh" ||
            std::string_view(argv[6]) != "--profile" || std::string_view(argv[8]) != "--frame")
            return usage();
        const bool rt = std::string_view(argv[7]) == "re3-rt";
        if (!rt && std::string_view(argv[7]) != "re3-legacy") return usage();
        std::optional<unsigned> slot, vertex;
        std::vector<std::filesystem::path> paths{argv[5]};
        for (int i = 10; i < argc; i += 2)
        {
            const std::string_view flag = argv[i];
            if (flag == "--vertex" && !vertex) vertex = asset_index(argv[i+1]);
            else if (rt && flag == "--slot" && !slot) slot = asset_index(argv[i+1]);
            else if (rt && flag == "--part" && paths.size() < 5) paths.emplace_back(argv[i+1]);
            else return usage();
        }
        const auto frame = real_value(argv[9]);
        Json origin;
        animation::MotionSample motion;
        if (rt) motion = rt_sample(argv[3], frame, slot, origin);
        else
        {
            const auto source = input(argv[3], ".mot.78", 128u << 20);
            const auto bytes = std::as_bytes(std::span(source));
            if (core::BinaryReader(bytes).read_u32() != 78u)
                throw std::runtime_error("Expected standalone MOT.78.");
            motion = animation::sample_mot78(bytes, frame).at(0);
        }
        const auto version = rt ? 2109108288u : 1902042334u;
        std::vector<render::SkinnedModel> models;
        std::size_t remaining = 128u << 20;
        for (const auto& path : paths)
        {
            const auto mesh = input(path, ".mesh." + std::to_string(version), remaining);
            remaining -= mesh.size();
            models.push_back(render::read_skinned_model(std::as_bytes(std::span(mesh)), version));
        }
        const auto& model = models.front();
        animation::PosedCharacter posed;
        if (rt && (slot || models.size() > 1)) posed = animation::pose_character(models, motion, 0);
        else
        {
            posed.pose = animation::evaluate_pose(model, motion);
            posed.character.parts.emplace_back().positions = render::skin_positions(model, posed.pose.global);
        }
        const auto& pose = posed.pose;
        const auto& points = posed.character.parts.front().positions;
        Json unresolved = Json::array();
        for (const auto &track : pose.unresolved)
            unresolved.push_back({{"bone", motion.bone_names.at(track.joint)},
                                  {"encoding", track.encoding},
                                  {"channel", channel_names[static_cast<unsigned>(track.channel)]}});
        Json result = {{"name", motion.name},
                       {"frame", motion.frame},
                       {"matched_bones", pose.matched_bones},
                       {"unmatched_bones", pose.unmatched},
                       {"applied_channels", pose.applied_channels},
                       {"unmatched_channels", pose.unmatched_channels},
                       {"unresolved", unresolved},
                       {"vertices", points.size()},
                       {"root_global", pose.global.at(0)},
                       {"partial", !pose.unmatched.empty() || !pose.unresolved.empty()}};
        if (!origin.is_null()) result["source"] = origin;
        if (vertex)
            result["vertex"] = {{"index", *vertex}, {"bind", model.positions.at(*vertex)},
                                {"posed", points.at(*vertex)}};
        if (models.size() > 1)
        {
            result["distinct_bones"] = posed.character.distinct_bones;
            result["parts"] = Json::array();
            std::size_t total = 0;
            for (std::size_t i = 0; i < models.size(); ++i)
            {
                const auto& part = posed.character.parts[i];
                total += part.positions.size();
                Json row = {{"file", paths[i].generic_string()}, {"root", models[i].bones.front().name},
                            {"bones", models[i].bones.size()}, {"shared_bones", part.shared_bones},
                            {"vertices", part.positions.size()}, {"root_global", part.global.front()}};
                if (vertex && *vertex < part.positions.size())
                    row["vertex"] = {{"index", *vertex}, {"bind", models[i].positions[*vertex]},
                                     {"posed", part.positions[*vertex]}};
                result["parts"].push_back(std::move(row));
            }
            result["total_vertices"] = total;
        }
        std::cout << result.dump(2) << '\n';
        return 0;
    }
    if (argc >= 3 && std::string_view(argv[2]) == "assemble")
    {
        if (argc < 10 || argc > 16 || argc % 2 || std::string_view(argv[4]) != "--profile" ||
            std::string_view(argv[5]) != "re2-legacy" || std::string_view(argv[6]) != "--lod")
            return usage();
        const auto lod = asset_index(argv[7]);
        std::vector<render::LegacySkinnedModel> models;
        auto load = [&](const char *path) {
            const auto data = input(path, ".mesh.1808312334", 32u << 20);
            models.push_back(render::read_legacy_skinned_model(std::as_bytes(std::span(data)), 1808312334u));
        };
        load(argv[3]);
        for (int i = 8; i < argc; i += 2)
        {
            if (std::string_view(argv[i]) != "--part")
                return usage();
            load(argv[i + 1]);
        }
        const auto character = animation::assemble_character(models, {}, lod);
        Json parts = Json::array();
        for (std::size_t i = 0; i < models.size(); ++i)
        {
            const auto &m = models[i];
            const auto &part = character.parts[i];
            float error = 0;
            for (std::size_t v = 0; v < part.positions.size(); ++v)
                for (unsigned j = 0; j < 3; ++j)
                    error = std::max(error, std::abs(m.positions[v][j] - part.positions[v][j]));
            std::size_t triangles = 0;
            for (std::size_t j = 0; j < part.selected.draw_count; ++j)
                triangles += m.draws[part.selected.first_draw + j].index_count / 3;
            parts.push_back({{"root", m.bones.front().name},
                             {"shared_bones", part.shared_bones},
                             {"triangles", triangles},
                             {"max_bind_error", error},
                             {"draws", part.selected.draw_count}});
        }
        std::cout << Json{{"lod", lod}, {"distinct_bones", character.distinct_bones}, {"parts", parts}}.dump(
                         2)
                  << '\n';
        return 0;
    }
    if (argc >= 3 && std::string_view(argv[2]) == "render")
    {
        if (argc != 12 || std::string_view(argv[4]) != "--material" ||
            std::string_view(argv[6]) != "--profile" || std::string_view(argv[7]) != "re2-legacy" ||
            std::string_view(argv[8]) != "--x64" || !argv[9][0] || std::string_view(argv[10]) != "--output" ||
            !std::string_view(argv[11]).ends_with(".png"))
            return usage();
        const auto mesh = input(argv[3], ".mesh.1808312334", 128u << 20);
        const auto mdf = input(argv[5], ".mdf2.10", 16u << 20);
        const auto model =
            render::read_re2_static_model(std::as_bytes(std::span(mesh)), std::as_bytes(std::span(mdf)));
        resource::Options options;
        options.root = resource::PathRoot::X64;
        options.max_bytes = 32u << 20;
        options.cache_bytes = 0;
        resource::Catalog catalog({{resource::Source::X64, argv[9]}}, options);
        const auto bound = render::load_re2_material_textures(model.materials, catalog);
        const auto frame = render::render_static(model, bound);
        if (!frame.visible_samples)
            throw std::runtime_error("No visible triangles.");
        const auto png = render::encode_png(frame);
        publish_asset(argv[11], png, [](auto) {});
        std::cout << Json{{"vertices", model.positions.size()},
                          {"triangles", model.indices.size() / 3},
                          {"textures", bound.textures.size()},
                          {"visible_samples", frame.visible_samples},
                          {"samples_by_material", frame.samples_by_material},
                          {"width", frame.width},
                          {"height", frame.height}}
                         .dump(2)
                  << '\n';
        return 0;
    }
    if (argc >= 3 && std::string_view(argv[2]) == "sample")
    {
        if ((argc != 8 && argc != 10) || std::string_view(argv[4]) != "--profile" ||
            std::string_view(argv[6]) != "--frame")
            return usage();
        const bool rt = std::string_view(argv[5]) == "re3-rt";
        if (!rt && std::string_view(argv[5]) != "re3-legacy") return usage();
        std::optional<unsigned> slot;
        if (argc == 10)
        {
            if (!rt || std::string_view(argv[8]) != "--slot") return usage();
            slot = asset_index(argv[9]);
        }
        const auto frame = real_value(argv[7]);
        std::vector<animation::MotionSample> poses;
        Json origin;
        if (rt) poses.push_back(rt_sample(argv[3], frame, slot, origin));
        else
        {
            const bool list = std::string_view(argv[3]).ends_with(".motlist.99");
            const auto source = input(argv[3], list ? ".motlist.99" : ".mot.78", 128u << 20);
            const auto bytes = std::as_bytes(std::span(source));
            if (core::BinaryReader(bytes).read_u32() != (list ? 99u : 78u))
                throw std::runtime_error("MOT version mismatch.");
            poses = animation::sample_mot78(bytes, frame);
        }
        Json result = Json::array();
        std::size_t remaining = 200000;
        for (const auto& pose : poses)
        {
            if (pose.tracks.size() > remaining) throw std::runtime_error("Motion report too large.");
            remaining -= pose.tracks.size();
            Json tracks = Json::array();
            for (const auto& t : pose.tracks)
            {
                Json row{{"joint", t.joint}, {"hash", t.name_hash}, {"encoding", t.encoding},
                         {"channel", channel_names[static_cast<unsigned>(t.channel)]}};
                if (t.value)
                {
                    row["value"] = *t.value;
                    if (t.channel != animation::Channel::rotation) row["value"].erase(3);
                }
                else row["unsupported"] = rt ? "unsupported RT channel encoding" : "disputed vector parameters";
                tracks.push_back(std::move(row));
            }
            result.push_back({{"name", pose.name}, {"frame", pose.frame}, {"tracks", std::move(tracks)}});
            if (!origin.is_null()) result.back()["source"] = origin;
        }
        std::cout << result.dump() << '\n';
        return 0;
    }
    if (argc >= 3 && std::string_view(argv[2]) == "directory")
    {
        if ((argc != 6 && argc != 8) || std::string_view(argv[4]) != "--profile") return usage();
        std::optional<std::filesystem::path> mesh;
        if (argc == 8)
        {
            if (std::string_view(argv[6]) != "--mesh") return usage();
            mesh = argv[7];
        }
        std::cout << inspect_directory(argv[3], argv[5], mesh).dump(2) << '\n';
        return 0;
    }
    if (argc >= 3 && std::string_view(argv[2]) == "skeleton")
    {
        if (argc < 6 || argc > 12 || argc % 2 || std::string_view(argv[4]) != "--profile") return usage();
        const std::string_view profile = argv[5];
        std::optional<std::size_t> vertex;
        std::optional<std::filesystem::path> material, stm;
        for (int i = 6; i < argc; i += 2)
        {
            const std::string_view option = argv[i];
            const std::string_view token = argv[i + 1];
            if (option == "--material" && !material && !token.empty() && profile == "re3-rt")
                material = argv[i + 1];
            else if (option == "--stm" && !stm && !token.empty() && profile == "re3-rt")
                stm = argv[i + 1];
            else if (option == "--vertex" && !vertex)
            {
                const auto end = token.data() + token.size();
                const auto parsed = std::from_chars(token.data(), end, vertex.emplace());
                if (parsed.ec != std::errc{} || parsed.ptr != end) return usage();
            }
            else return usage();
        }
        if (stm && !material) return usage();
        std::cout << inspect_skin(argv[3], profile, vertex, material, stm).dump(2) << '\n';
        return 0;
    }
    const bool edit = argc >= 3 && std::string_view(argv[2]) == "set-triangle";
    const bool materials = argc >= 3 && std::string_view(argv[2]) == "materials";
    const bool parameter = argc >= 3 && std::string_view(argv[2]) == "set-parameter";
    if (parameter)
    {
        if (argc != 16 || std::string_view(argv[4]) != "--profile" ||
            std::string_view(argv[6]) != "--material" || std::string_view(argv[8]) != "--property" ||
            std::string_view(argv[10]) != "--component" || std::string_view(argv[12]) != "--value" ||
            std::string_view(argv[14]) != "--output")
            return usage();
    }
    else if (materials)
    {
        if (argc < 6 || argc > 8 || std::string_view(argv[4]) != "--profile" ||
            (argc == 7 && std::string_view(argv[6]) != "--layout") ||
            (argc == 8 && (!argv[7][0] || std::string_view(argv[7]).starts_with("--"))))
            return usage();
    }
    else if (argc < 8 || argc % 2 || (!edit && std::string_view(argv[2]) != "inspect") ||
             std::string_view(argv[4]) != "--material" || std::string_view(argv[6]) != "--profile")
        return usage();

    const std::string_view profile = argv[(materials || parameter) ? 5 : 7];
    const bool re3 = profile == "re3-legacy";
    const bool dmc = profile == "dmc5";
    const auto* layout = legacy_layout(profile);
    if (materials || parameter)
    {
        const auto* route = resource::find_mdf2_route(profile);
        if (!route || (route->inspection_only() && argc != 7)) return usage();
        if (parameter && !layout && route->profile != resource::Mdf2Profile::Re3Rt) return usage();
        if (argc == 8 && !(profile == "re2-legacy" && std::string_view(argv[6]) == "--x64") &&
            !(profile == "re3-rt" && std::string_view(argv[6]) == "--stm"))
            return usage();
        const auto version = route->suffix;
        const auto suffix = ".mdf2." + std::to_string(version);
        const auto mdf = input(argv[3], suffix, 16u << 20);
        const auto bytes = std::as_bytes(std::span(mdf));
        if (parameter)
        {
            const auto component = asset_index(argv[11]);
            const auto value = real_value(argv[13]);
            set_parameter(bytes, *route, argv[7], argv[9], component, value, argv[15]);
            std::cout << Json{{"profile", profile}, {"material", argv[7]}, {"property", argv[9]},
                               {"component", component}, {"value", value}, {"reopened", true}}.dump(2) << '\n';
            return 0;
        }
        Json result = {{"profile", profile}};
        if (argc == 7)
        {
            const auto file = render::inspect_mdf2(bytes, version, route->profile);
            report_materials(result, file.materials, &file);
            result["layout"] = material_layout(file);
        }
        else
        {
            const auto rows = render::read_mdf2_materials(bytes, version, route->profile);
            report_materials(result, rows);
            if (argc == 8)
            {
                if (route->profile == resource::Mdf2Profile::Re3Rt) bind_rt_textures(result, rows, argv[7]);
                else bind_textures(result, rows, argv[7]);
            }
        }
        std::cout << result.dump(2) << '\n';
        return 0;
    }

    if (!layout) return usage();
    const auto suffix = ".mdf2." + std::to_string(layout->mdf);
    const auto mesh_suffix = ".mesh." + std::to_string(layout->mesh);
    if (edit)
    {
        if (!dmc || argc != 16 || std::string_view(argv[8]) != "--triangle" ||
            std::string_view(argv[10]) != "--indices" || std::string_view(argv[14]) != "--output")
            return usage();
        const auto mesh = input(argv[3], mesh_suffix, 128u << 20);
        const auto mdf = input(argv[5], suffix, 16u << 20);
        set_triangle(std::as_bytes(std::span(mesh)), std::as_bytes(std::span(mdf)),
                     asset_index(argv[9]), {asset_index(argv[11]), asset_index(argv[12]), asset_index(argv[13])},
                     argv[15]);
        return 0;
    }

    std::optional<std::size_t> index;
    std::optional<unsigned> triangle;
    std::optional<std::filesystem::path> root;
    for (int i = 8; i < argc; i += 2)
    {
        const std::string_view option = argv[i];
        const std::string_view token = argv[i + 1];
        if (option == "--x64" && !re3 && !dmc && !root && !token.empty())
            root = argv[i + 1];
        else if (option == "--triangle" && dmc && !triangle)
            triangle = asset_index(token);
        else if (option == "--vertex" && !index)
        {
            std::size_t value{};
            const auto end = token.data() + token.size();
            const auto parsed = std::from_chars(token.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end) return usage();
            index = value;
        }
        else return usage();
    }
    const auto mesh = input(argv[3], mesh_suffix, 128u * 1024 * 1024);
    const auto mdf = input(argv[5], suffix, 16u * 1024 * 1024);
    const auto model = render::read_legacy_static_model(std::as_bytes(std::span(mesh)),
                                                        std::as_bytes(std::span(mdf)), layout->profile);
    auto result = report(model, index, profile);
    if (triangle)
    {
        const auto first = triangle_start(model, *triangle);
        result["triangle"] = {{"index", *triangle},
                              {"local_indices", {model.indices[first], model.indices[first + 1],
                                                 model.indices[first + 2]}}};
    }
    if (root) bind_textures(result, model.materials, *root);
    std::cout << result.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
