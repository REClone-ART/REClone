#include "reclone/resource/dependencies.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/resource/path.hpp"
#include "reclone/user/re3_user_reader.hpp"

#include <algorithm>
#include <set>
#include <span>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
class Walk
{
public:
    explicit Walk(Catalog& catalog) : catalog_(catalog) {}

    DependencyGraph run(std::string_view root)
    {
        const auto match = catalog_.resolve(root);
        if (!match.selected || !match.key.ends_with(".user.2"))
        {
            throw std::runtime_error("Dependency inspection requires a resolved RE3 USER.2 root.");
        }
        visit(*match.selected);
        return std::move(graph_);
    }

private:
    Catalog& catalog_;
    DependencyGraph graph_;
    std::set<std::size_t> active_;
    std::set<std::size_t> seen_;
    std::size_t candidates_left_ = 65536;
    std::size_t units_left_ = 2u << 20;

    void identify(Dependency& edge, const Bytes& region, std::size_t base, std::uint64_t offset)
    {
        if (!offset)
        {
            edge.target.status = "absent";
            return;
        }

        // Re3UserReader has already validated each offset, pool and terminator.
        core::BinaryReader reader(std::as_bytes(std::span(region)));
        reader.seek(static_cast<std::size_t>(offset));
        edge.string_offset = base + reader.position();
        bool ascii = true;
        while (const auto unit = reader.read_u16())
        {
            if (edge.original.size() == 1024 || !units_left_)
            {
                throw std::runtime_error("Dependency path budget exceeded.");
            }
            --units_left_;
            edge.original.push_back(static_cast<char16_t>(unit));
            ascii = ascii && unit < 128;
        }
        if (!ascii)
        {
            edge.target.status = "unsupported-encoding";
            return;
        }
        for (auto unit : edge.original)
        {
            edge.path.push_back(static_cast<char>(unit));
        }
        try
        {
            edge.target = catalog_.resolve(re3_dependency_key(edge.path));
        }
        catch (const std::invalid_argument&)
        {
            edge.target.status = "invalid-path";
        }
        if (edge.target.candidates.size() > candidates_left_)
        {
            throw std::runtime_error("Dependency candidate budget exceeded.");
        }
        candidates_left_ -= edge.target.candidates.size();
    }

    void collect(std::size_t source, const user::Re3UserDocument& doc)
    {
        const auto table = [&](const char* name, const Bytes& region, std::size_t base,
                               std::uint64_t start, std::uint32_t count,
                               bool userdata, bool inner) {
            if (!count)
            {
                return;
            }
            core::BinaryReader reader(std::as_bytes(std::span(region)));
            reader.seek(static_cast<std::size_t>(start));
            for (std::uint32_t i = 0; i < count; ++i)
            {
                catalog_.checkpoint();
                if (graph_.edges.size() >= 16384)
                {
                    throw std::runtime_error("Dependency edge budget exceeded.");
                }
                Dependency edge{};
                edge.source = source;
                edge.table = name;
                edge.ordinal = i;
                edge.record_offset = base + reader.position();
                if (userdata)
                {
                    const auto word = reader.read_u32();
                    reader.skip(4);
                    if (inner)
                    {
                        edge.instance = word;
                    }
                }
                identify(edge, region, base, reader.read_u64());
                graph_.edges.push_back(std::move(edge));
            }
        };
        table("user.resources", doc.prefix, 0, doc.resources.file_offset,
              doc.resources.count, false, false);
        table("user.userdata", doc.prefix, 0, doc.userdata.file_offset,
              doc.userdata.count, true, false);
        table("rsz.userdata", doc.rsz.raw_data, doc.rsz_offset(),
              *doc.rsz.header.userdata_info_offset, *doc.rsz.header.userdata_count, true, true);
    }

    void visit(std::size_t id)
    {
        catalog_.checkpoint();
        const auto size = catalog_.entries().at(id).size;
        if (active_.size() >= 32 || seen_.size() >= 1024 ||
            size > user::Re3UserReader::max_file_bytes ||
            size > (128u << 20) - graph_.decoded_bytes)
        {
            throw std::runtime_error("Dependency depth, node or byte budget exceeded.");
        }
        active_.insert(id);
        seen_.insert(id);
        graph_.users.push_back(id);
        graph_.decoded_bytes += static_cast<std::size_t>(size);

        const auto start = graph_.edges.size();
        {
            const auto bytes = catalog_.read(id);
            const auto parsed = user::Re3UserReader{}.read(*bytes);
            if (!parsed.succeeded())
            {
                throw std::runtime_error("USER entry " + std::to_string(id) + ": " +
                                         parsed.error_message);
            }
            collect(id, *parsed.document);
        }
        // Release the parsed document before recursing. Child appends can
        // move the vector, so never reuse an edge reference after visit().
        const auto end = graph_.edges.size();
        for (auto i = start; i < end; ++i)
        {
            catalog_.checkpoint();
            auto& edge = graph_.edges[i];
            const auto target = edge.target.selected;
            if (!target)
            {
                edge.traversal = "skipped";
                graph_.unresolved += edge.target.status != "absent";
            }
            else if (!edge.target.key.ends_with(".user.2"))
            {
                edge.traversal = "leaf";
            }
            else if (active_.contains(*target))
            {
                edge.traversal = "cycle";
            }
            else if (seen_.contains(*target))
            {
                edge.traversal = "shared";
            }
            else
            {
                edge.traversal = "followed";
                visit(*target);
            }
        }
        active_.erase(id);
    }
};
} // namespace

DependencyGraph trace_user_dependencies(Catalog& catalog, std::string_view root)
{
    return Walk(catalog).run(root);
}

MotionBankDependencies load_re3_motion_bank(Catalog& catalog, std::string_view root)
{
    const auto source = catalog.resolve(root);
    if (!source.selected || !source.key.ends_with(".motbank.3"))
    {
        throw std::runtime_error("Expected a resolved RE3 MOTBANK.3 root.");
    }
    MotionBankDependencies graph;
    std::size_t candidates_left = 65536;
    std::size_t slots_left = 65535;
    const auto read = [&](std::size_t id, std::uint32_t expected) {
        catalog.checkpoint();
        const auto size = catalog.entries().at(id).size;
        if (size > (128u << 20) - graph.decoded_bytes)
        {
            throw std::runtime_error("Motion dependency byte budget exceeded.");
        }
        const auto bytes = catalog.read(id);
        const auto data = std::as_bytes(std::span(*bytes));
        if (core::BinaryReader(data).read_u32() != expected)
        {
            throw std::runtime_error("Motion dependency version does not match its filename.");
        }
        graph.decoded_bytes += bytes->size();
        return read_re3_motion_directory(data);
    };
    graph.bank = read(*source.selected, 3);

    const auto resolve = [&](std::string_view path, std::string_view suffix) {
        catalog.checkpoint();
        Match match;
        if (path.empty())
        {
            match.status = "absent";
        }
        else if (std::any_of(path.begin(), path.end(), [](unsigned char c) { return c >= 128; }))
        {
            match.status = "unsupported-encoding";
        }
        else
        {
            try
            {
                const auto key = re3_dependency_key(path);
                if (key.ends_with(suffix))
                {
                    match = catalog.resolve(key);
                }
                else
                {
                    match.status = "unsupported-target";
                }
            }
            catch (const std::invalid_argument&)
            {
                match.status = "invalid-path";
            }
        }
        if (match.candidates.size() > candidates_left)
        {
            throw std::runtime_error("Motion dependency candidate budget exceeded.");
        }
        candidates_left -= match.candidates.size();
        if (!match.selected && match.status != "absent") ++graph.unresolved;
        return match;
    };
    graph.uvar = resolve(graph.bank.uvar_path.value_or(""), ".uvar.2");
    graph.jmap = resolve(graph.bank.jmap_path.value_or(""), ".jmap.11");
    for (const auto& path : graph.bank.list_paths)
    {
        auto& target = graph.targets.emplace_back(resolve(path, ".motlist.99"));
        if (!target.selected || graph.lists.contains(*target.selected)) continue;
        if (graph.lists.size() >= 1024)
        {
            throw std::runtime_error("Motion dependency list budget exceeded.");
        }
        auto directory = read(*target.selected, 99);
        const auto slots = directory.motions.size() + directory.tree_slots + directory.empty_slots;
        if (slots > slots_left)
        {
            throw std::runtime_error("Motion dependency slot budget exceeded.");
        }
        slots_left -= slots;
        graph.lists.emplace(*target.selected, std::move(directory));
    }
    return graph;
}
} // namespace reclone::resource
