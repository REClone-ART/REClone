#include "sf6_material_io.hpp"
#include "asset_io.hpp"

#include <nlohmann/json.hpp>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace reclone::cli::sf6
{
namespace fs = std::filesystem;
using Json = nlohmann::json;

std::uint32_t suffix(std::string_view name, std::string_view extension)
{
    const auto at = name.rfind(extension);
    if (at == std::string_view::npos || !at || name[at-1] == '/')
        throw std::runtime_error("Expected a versioned SF6 material resource.");
    const auto digits = name.substr(at + extension.size());
    const auto version = asset_index(digits);
    if (digits.front() == '0' || !resource::sf6_mmtr_version(version))
        throw std::runtime_error("Expected SF6 revision 221102761 or 250109895.");
    return version;
}

std::string mounted_key(const resource::Catalog& catalog, const fs::path& root, const fs::path& file)
{
    if (!fs::is_regular_file(fs::symlink_status(file)))
        throw std::runtime_error("Expected a regular SF6 material resource.");
    const auto relative = fs::canonical(file).lexically_relative(fs::canonical(root));
    if (relative.empty() || *relative.begin() == "..")
        throw std::runtime_error("Expected a material resource inside the STM directory.");
    const auto key = std::string(resource::native_prefix(resource::PathRoot::Stm)) + relative.generic_string();
    const auto match = catalog.resolve(key);
    if (!match.selected || !fs::equivalent(file, root / catalog.entries().at(*match.selected).spelling))
        throw std::runtime_error("Expected one exact mounted material key.");
    return match.key;
}

std::vector<std::string> available_keys(const resource::Catalog& catalog, std::span<const std::string> candidates)
{
    std::vector<std::string> available;
    for (const auto& candidate : candidates)
    {
        const auto match = catalog.resolve(candidate);
        if (match.selected) available.push_back(candidate);
        else if (match.status != "missing")
            throw std::runtime_error("MMTR member key is not unique in the STM directory.");
    }
    return available;
}

render::Mdf2Inspection read_material(const fs::path& path)
{
    if (!path.filename().string().ends_with(".mdf2.31") || !fs::is_regular_file(fs::symlink_status(path)))
        throw std::runtime_error("Expected a regular .mdf2.31 file.");
    const auto bytes = user_io::read_file(path, 16u << 20);
    return render::inspect_mdf2(std::as_bytes(std::span(bytes)), 31, resource::Mdf2Profile::Sf6Reasy);
}

std::optional<TraceSelection> trace_selection(int& argc, char* argv[])
{
    render::Sf6TraceOptions options;
    int end = argc;
    while (end > 0)
    {
        const std::string_view flag(argv[end - 1]);
        if (flag == "--trace-sampler-heap" && !options.sampler_heap) options.sampler_heap = true;
        else if (flag == "--trace-resource-heap" && !options.resource_heap) options.resource_heap = true;
        else break;
        --end;
    }
    if (end < 14 || std::string_view(argv[end - 3]) != "--trace-ps") return {};
    const TraceSelection selection{asset_index(argv[end - 2]), asset_index(argv[end - 1]), options};
    argc = end - 3;
    return selection;
}

InspectedMaster InspectionBudget::read(resource::Catalog& catalog, const std::string& key,
                                        const render::Mdf2MaterialRecord& row, std::size_t comparisons)
{
    const auto index = catalog.resolve(key).selected;
    if (!index) throw std::runtime_error("Expected a unique mounted MMTR resource.");
    const auto length = catalog.entries().at(*index).size;
    if (length > resource::sf6_mmtr_limit || length > bytes_left)
        throw std::runtime_error("SF6 MMTR input budget exceeded.");
    bytes_left -= static_cast<std::size_t>(length);
    const auto bytes = catalog.read(*index);
    auto doc = resource::inspect_sf6_mmtr(std::as_bytes(std::span(*bytes)), suffix(key, ".mmtr."));

    // Both readers bound the number of records in a single document.
    std::size_t cost = row.properties.size() + row.textures.size() + row.gpbf.size();
    for (const auto& target : doc.targets)
        for (const auto& program : target)
        {
            cost += 1 + program.declarations.size();
            for (const auto& d : program.declarations) cost += d.variables.size();
        }
    if (cost && comparisons > records_left / cost)
        throw std::runtime_error("Too many SF6 MMTR comparison records.");
    records_left -= cost * comparisons;
    // Trace only the immutable byte snapshot used to inspect this member.
    return {std::move(doc), bytes};
}

namespace
{
std::string_view evidence(render::Sf6Match match)
{
    switch (match)
    {
    case render::Sf6Match::Exact: return "exact";
    case render::Sf6Match::CaseFolded: return "case_folded";
    case render::Sf6Match::Ambiguous: return "ambiguous";
    case render::Sf6Match::Unobserved: return "unobserved";
    }
    throw std::logic_error("Invalid SF6 comparison result.");
}

Json float_value(std::optional<std::uint32_t> bits)
{
    if (!bits) return nullptr;
    const auto value = std::bit_cast<float>(*bits);
    if (!std::isfinite(value)) return nullptr;
    return value;
}

const char* operand_name(render::Sf6SampleInput::Operand operand)
{
    using Operand = render::Sf6SampleInput::Operand;
    switch (operand)
    {
    case Operand::Coordinate: return "coordinate";
    case Operand::Lod: return "lod";
    case Operand::Bias: return "bias";
    case Operand::Clamp: return "clamp";
    case Operand::Ddx: return "ddx";
    case Operand::Ddy: return "ddy";
    case Operand::CompareValue: return "compare_value";
    }
    throw std::logic_error("Invalid SF6 sampling operand.");
}

void float_vector(Json& item, const char* values, const char* raw, const auto& components)
{
    for (const auto bits : components)
    {
        item[values].push_back(float_value(bits));
        item[raw].push_back(bits ? Json(*bits) : Json(nullptr));
    }
}

void sample_arguments(Json& item, const auto& sample)
{
    const auto& s = sample.sampler;
    Json sampler = {{"create_bit", s.create_bit}, {"annotation_bit", s.annotation_bit},
                    {"properties", s.properties}, {"non_uniform", s.non_uniform}};
    if (s.heap)
    {
        sampler["source"] = "sampler_heap";
        sampler["comparison"] = s.heap->comparison;
        sampler["heap_index"] = s.heap->index ? Json(*s.heap->index) : Json(nullptr);
    }
    else
    {
        sampler["space"] = s.space;
        sampler["lower"] = s.lower;
        sampler["upper"] = s.upper;
        sampler["register"] = s.register_index ? Json(*s.register_index) : Json(nullptr);
    }
    if (s.material_index)
    {
        const auto& index = *s.material_index;
        sampler["word_byte_offset"] = index.word_byte_offset;
        sampler["extract_bit"] = index.extract_bit;
        if (index.index_add_bit) sampler["index_add_bit"] = *index.index_add_bit;
    }
    item["sampler"] = std::move(sampler);
    float_vector(item, "coordinates", "coordinate_bits", sample.coordinate_bits);
    for (const auto& input : sample.material_inputs)
    {
        Json source = {{"operand", operand_name(input.operand)},
                       {"word_byte_offset", input.word_byte_offset}, {"extract_bit", input.extract_bit},
                       {"bitcast_bit", input.bitcast_bit}};
        if (input.coordinate) source["component"] = *input.coordinate;
        item["material_inputs"].push_back(std::move(source));
    }
}

void comparison_value(Json& item, std::optional<std::uint32_t> bits)
{
    item["compare_value"] = float_value(bits);
    item["compare_value_bits"] = bits ? Json(*bits) : Json(nullptr);
}

Json operation(const render::Sf6Operation& op)
{
    using Kind = render::Sf6Operation::Kind;
    Json item = {{"bit_offset", op.bit_offset}};
    for (const auto& status : op.access_checks)
        item["access_checks"].push_back({{"extract_bit", status.extract_bit}, {"check_bit", status.check_bit}});
    switch (op.kind)
    {
    case Kind::GetDimensions: item["kind"] = "getDimensions"; break;
    case Kind::TextureLoad: item["kind"] = "textureLoad"; break;
    case Kind::RawBufferLoad: item["kind"] = "rawBufferLoad"; break;
    case Kind::CalculateLOD:
    {
        const auto& query = op.lod_query.value();
        item["kind"] = "calculateLOD";
        sample_arguments(item, query);
        item["clamped"] = query.clamped;
        break;
    }
    case Kind::TextureGather:
    case Kind::TextureGatherCmp:
    {
        const auto& gather = op.gather.value();
        const bool comparison = op.kind == Kind::TextureGatherCmp;
        item["kind"] = comparison ? "textureGatherCmp" : "textureGather";
        sample_arguments(item, gather);
        item["channel"] = gather.channel;
        Json offsets = Json::array();
        for (const auto offset : gather.offsets)
            offsets.push_back(offset ? Json(*offset) : Json(nullptr));
        item["offsets"] = std::move(offsets);
        for (const auto& source : gather.offset_inputs)
            item["offset_inputs"].push_back({{"component", source.component},
                                             {"word_byte_offset", source.word_byte_offset},
                                             {"extract_bit", source.extract_bit}});
        if (comparison) comparison_value(item, gather.compare_value_bits);
        break;
    }
    case Kind::SampleLevel:
    {
        const auto& sample = op.sample_level.value();
        item["kind"] = "sampleLevel";
        sample_arguments(item, sample);
        item["offsets"] = sample.offsets;
        item["lod"] = float_value(sample.lod_bits);
        item["lod_bits"] = sample.lod_bits ? Json(*sample.lod_bits) : Json(nullptr);
        if (sample.lod_query_bit) item["lod_query_bit"] = *sample.lod_query_bit;
        break;
    }
    case Kind::Sample:
    case Kind::SampleBias:
    case Kind::SampleGrad:
    case Kind::SampleCmp:
    case Kind::SampleCmpLevelZero:
    {
        const auto& sample = op.sample.value();
        sample_arguments(item, sample);
        item["offsets"] = sample.offsets;
        if (op.kind == Kind::SampleGrad)
        {
            item["kind"] = "sampleGrad";
            float_vector(item, "ddx", "ddx_bits", sample.ddx_bits);
            float_vector(item, "ddy", "ddy_bits", sample.ddy_bits);
        }
        else if (op.kind == Kind::SampleCmp || op.kind == Kind::SampleCmpLevelZero)
        {
            item["kind"] = op.kind == Kind::SampleCmp ? "sampleCmp" : "sampleCmpLevelZero";
            comparison_value(item, sample.compare_value_bits);
            if (op.kind == Kind::SampleCmpLevelZero) break;
        }
        else if (op.kind == Kind::SampleBias)
        {
            item["kind"] = "sampleBias";
            item["bias"] = float_value(sample.bias_bits);
            item["bias_bits"] = sample.bias_bits ? Json(*sample.bias_bits) : Json(nullptr);
        }
        else item["kind"] = "sample";
        item["clamp_present"] = sample.clamp_present;
        item["clamp"] = float_value(sample.clamp_bits);
        item["clamp_bits"] = sample.clamp_bits ? Json(*sample.clamp_bits) : Json(nullptr);
        break;
    }
    }
    return item;
}

Json resource_handle(const render::Sf6ResourceHandle& handle)
{
    Json item = {{"create_bit", handle.create_bit}, {"annotation_bit", handle.annotation_bit},
                 {"properties", handle.properties}, {"srv_type", handle.srv_type},
                 {"matches_slot", handle.matches_slot}, {"operations", Json::array()}};
    if (handle.non_uniform.has_value()) item["non_uniform"] = *handle.non_uniform;
    for (const auto& op : handle.operations) item["operations"].push_back(operation(op));
    return item;
}

Json pixel_shader(const InspectedMaster& master, const render::Sf6Comparison& report, TraceSelection selection)
{
    const auto& targets = master.document.targets;
    if (selection.target >= targets.size() || selection.program >= targets[selection.target].size())
        throw std::runtime_error("Expected an existing SF6 target and program for --trace-ps.");
    const auto& program = targets[selection.target][selection.program];
    const auto trace = render::trace_sf6_dxil(std::as_bytes(std::span(*master.bytes)), program, report,
                                              selection.options);
    Json data = {{"target", selection.target}, {"program", selection.program}, {"program_offset", program.offset},
                 {"shader_model", "ps_6_6"}, {"payload_offset", trace.payload_offset},
                 {"bitcode_offset", trace.bitcode_offset}, {"word_reads", Json::array()}};
    if (trace.arena_register) data["arena_register"] = *trace.arena_register;
    if (trace.input_id)
        data["material_input"] = {{"id", *trace.input_id}, {"row", *trace.input_row}};
    for (const auto& word : trace.reads)
    {
        Json read = {{"byte_offset", word.byte_offset}, {"lane", word.lane}, {"load_bit", word.load_bit},
                     {"extract_bit", word.extract_bit}, {"handles", Json::array()}};
        if (word.descriptor) read["descriptor"] = *word.descriptor;
        for (const auto& handle : word.handles) read["handles"].push_back(resource_handle(handle));
        for (const auto& array : word.bound_arrays)
        {
            auto item = resource_handle(array.handle);
            item["space"] = array.space;
            item["lower"] = array.lower;
            item["upper"] = array.upper;
            item["non_uniform"] = array.non_uniform;
            item["element"] = nullptr;
            if (array.index_add_bit) item["index_add_bit"] = *array.index_add_bit;
            read["bound_arrays"].push_back(std::move(item));
        }
        data["word_reads"].push_back(std::move(read));
    }
    return data;
}
} // namespace

Json comparison(const render::Sf6Comparison& report, const InspectedMaster& master,
                std::optional<TraceSelection> trace)
{
    Json data = {{"allocation_size", report.allocation_size}, {"user_material", report.user_material},
                 {"parameter_size_checked", report.parameter_size_checked},
                 {"texture_name_srv_types", report.texture_name_srv_types},
                 {"descriptors", Json::array()}, {"parameters", Json::array()}, {"extra_parameters", Json::array()}};
    if (report.baked_offset) data["baked_offset"] = *report.baked_offset;
    for (const auto& d : report.descriptors)
    {
        Json item = {{"kind", d.gpu_buffer ? "gpu_buffer" : "texture"}, {"index", d.index}, {"name", d.name},
                     {"byte_offset", d.byte_offset}, {"match", evidence(d.match)}};
        if (d.type)
        {
            item["declared_name"] = d.declared_name;
            item["type"] = *d.type;
        }
        data["descriptors"].push_back(std::move(item));
    }
    for (const auto& p : report.parameters)
    {
        Json item = {{"name", p.name}, {"byte_offset", p.byte_offset}, {"byte_size", p.byte_size},
                     {"match", evidence(p.match)}};
        if (!p.declared_name.empty()) item["declared_name"] = p.declared_name;
        data["parameters"].push_back(std::move(item));
    }
    for (const auto& p : report.extra_parameters)
        data["extra_parameters"].push_back({{"name", p.name}, {"byte_offset", p.byte_offset},
                                            {"byte_size", p.byte_size}});
    if (trace) data["pixel_shader"] = pixel_shader(master, report, *trace);
    return data;
}
} // namespace reclone::cli::sf6
