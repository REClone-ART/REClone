#include "reclone/resource/catalog.hpp"
#include "reclone/resource/path.hpp"
#include "pak.hpp"

#include <algorithm>
#include <deque>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace reclone::resource
{
namespace fs = std::filesystem;
namespace
{
void reject_link(const fs::path& path)
{
    if (fs::is_symlink(fs::symlink_status(path)))
    {
        throw std::runtime_error("Links are unsupported in resource mounts.");
    }
#ifdef _WIN32
    const auto flags = GetFileAttributesW(path.c_str());
    if (flags == INVALID_FILE_ATTRIBUTES || (flags & FILE_ATTRIBUTE_REPARSE_POINT))
    {
        throw std::runtime_error("Missing or redirected resource path.");
    }
#endif
}

struct Archive
{
    std::ifstream stream;
    std::uint64_t size = 0;
    fs::file_time_type modified;
    std::uint32_t fingerprint = 0;
};

struct Bucket
{
    std::vector<std::size_t> indices;
    std::vector<std::string> names;
    std::string first_key;
    bool collision = false;

    void record(std::string key)
    {
        if (first_key.empty())
        {
            first_key = std::move(key);
        }
        else if (first_key != key)
        {
            collision = true;
        }
    }
};
} // namespace

struct Catalog::Impl
{
    Options options;
    std::vector<Mount> mounts;
    std::vector<Archive> archives;
    std::vector<Entry> entries;
    std::vector<fs::file_time_type> modified;
    std::map<std::uint64_t, Bucket> index;
    std::map<std::size_t, std::shared_ptr<const Bytes>> cache;
    std::deque<std::size_t> fifo;
    std::size_t cached_bytes = 0;
    std::size_t duplicates = 0;
    std::size_t missing = 0;
    std::size_t path_budget = 64u << 20;
    std::size_t visits = 0;

    void scan(std::size_t id)
    {
        const auto& root = mounts[id].path;
        struct File
        {
            Entry entry;
            fs::file_time_type time;
        };
        std::vector<File> files;
        for (auto it = fs::recursive_directory_iterator(root); it != fs::recursive_directory_iterator(); ++it)
        {
            detail::checkpoint(options.stop);
            if (++visits > 1000000 || it.depth() > 64)
            {
                throw std::runtime_error("Native directory traversal budget exceeded.");
            }
            reject_link(it->path());
            if (it->is_directory())
            {
                continue;
            }
            if (!it->is_regular_file() || entries.size() + files.size() >= detail::max_entries)
            {
                throw std::runtime_error("Unsupported loose entry or excessive resource count.");
            }
            auto spelling = it->path().lexically_relative(root).generic_string();
            if (spelling.find('\\') != std::string::npos || spelling.size() > path_budget)
            {
                throw std::runtime_error("Invalid loose name or total path budget exceeded.");
            }
            path_budget -= spelling.size();
            const auto hash = path_hash(std::string(native_prefix(options.root)) + spelling, options.root);
            const auto size = it->file_size();
            files.push_back({{id, hash, std::move(spelling), 0, size, size, Codec::Stored, 0},
                             it->last_write_time()});
        }
        // Directory iteration order is platform dependent.
        std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
            return a.entry.spelling < b.entry.spelling;
        });
        for (auto& f : files)
        {
            detail::checkpoint(options.stop);
            entries.push_back(std::move(f.entry));
            modified.push_back(f.time);
        }
    }

    void load_names(const fs::path& path)
    {
        if (!fs::is_regular_file(path) || fs::file_size(path) > (32u << 20))
        {
            throw std::runtime_error("Expected a local name list up to 32 MiB.");
        }
        std::ifstream file(path, std::ios::binary);
        load_names(file);
    }

    void load_names(std::istream& file)
    {
        std::string line;
        std::size_t number = 0;
        while (std::getline(file, line))
        {
            detail::checkpoint(options.stop);
            if (++number > detail::max_entries)
            {
                throw std::runtime_error("Too many resource names.");
            }
            if (number == 1 && line.starts_with("\xef\xbb\xbf"))
            {
                line.erase(0, 3);
            }
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            if (line.empty())
            {
                continue;
            }
            const auto key = normalize_path(line, options.root);
            auto& bucket = index[path_hash(key, options.root)];
            if (std::ranges::any_of(bucket.names, [&](const auto& n) {
                    return normalize_path(n, options.root) == key;
                }))
            {
                ++duplicates;
                continue;
            }
            if (bucket.names.size() >= 16)
            {
                throw std::runtime_error("Too many names with the same hash.");
            }
            bucket.record(key);
            bucket.names.push_back(line);
            missing += bucket.indices.empty();
        }
        if (!file.eof() || file.bad())
        {
            throw std::runtime_error("Cannot read resource name list.");
        }
    }

    fs::path validate(std::size_t id) const
    {
        const auto& e = entries.at(id);
        const auto& mount = mounts[e.mount];
        const auto& archive = archives[e.mount];
        const bool loose = mount.source != Source::Pak;
        auto path = mount.path;
        reject_link(path);
        if (loose)
        {
            for (const auto& part : fs::path(e.spelling))
            {
                path /= part;
                reject_link(path);
            }
        }
        if (!fs::is_regular_file(path) || fs::file_size(path) != (loose ? e.size : archive.size) ||
            fs::last_write_time(path) != (loose ? modified[id] : archive.modified))
        {
            throw std::runtime_error("Resource source changed. Rebuild the catalog.");
        }
        return path;
    }
};

Catalog::Catalog(std::vector<Mount> mounts, Options options, std::string name_list)
    : impl_(std::make_unique<Impl>())
{
    auto& p = *impl_;
    if (mounts.empty() || mounts.size() > 32 || !options.max_bytes ||
        options.max_bytes > (256u << 20) || options.cache_bytes > (256u << 20))
    {
        throw std::invalid_argument("Invalid resource limits or mount count.");
    }
    if (name_list.size() > (32u << 20) || (!name_list.empty() && options.names))
    {
        throw std::invalid_argument("Expected a single name list up to 32 MiB.");
    }
    p.options = std::move(options);
    p.mounts = std::move(mounts);
    p.archives.resize(p.mounts.size());
    for (std::size_t id = 0; id < p.mounts.size(); ++id)
    {
        checkpoint();
        auto& m = p.mounts[id];
        reject_link(m.path);
        m.path = fs::canonical(m.path);
        if (m.source != Source::Pak)
        {
            if ((m.source == Source::X64) != (p.options.root == PathRoot::X64))
            {
                throw std::invalid_argument("Mount does not match the selected native root.");
            }
            p.scan(id);
        }
        else
        {
            if (!fs::is_regular_file(m.path))
            {
                throw std::runtime_error("Expected a regular PAK file.");
            }
            auto& a = p.archives[id];
            a.modified = fs::last_write_time(m.path);
            a.size = fs::file_size(m.path);
            a.stream.open(m.path, std::ios::binary);
            if (!a.stream)
            {
                throw std::runtime_error("Cannot open resource archive.");
            }
            a.fingerprint = detail::index_pak(a.stream, a.size, id, p.entries, p.options.stop);
            p.modified.resize(p.entries.size());
        }
    }

    for (std::size_t i = 0; i < p.entries.size(); ++i)
    {
        checkpoint();
        const auto& entry = p.entries[i];
        auto& bucket = p.index[entry.hash];
        bucket.indices.push_back(i);
        if (!entry.spelling.empty())
        {
            bucket.record(normalize_path(std::string(native_prefix(p.options.root)) + entry.spelling,
                                         p.options.root));
        }
    }
    if (p.options.names)
    {
        p.load_names(*p.options.names);
    }
    else if (!name_list.empty())
    {
        std::istringstream names(std::move(name_list));
        p.load_names(names);
    }
}

Catalog::~Catalog() = default;
void Catalog::checkpoint() const { detail::checkpoint(impl_->options.stop); }
const std::vector<Entry>& Catalog::entries() const { return impl_->entries; }
std::size_t Catalog::duplicate_names() const { return impl_->duplicates; }
std::size_t Catalog::unmatched_names() const { return impl_->missing; }
std::uint32_t Catalog::fingerprint(std::size_t id) const { return impl_->archives.at(id).fingerprint; }

const std::vector<std::string>& Catalog::names(std::uint64_t hash) const
{
    static const std::vector<std::string> empty;
    const auto it = impl_->index.find(hash);
    return it == impl_->index.end() ? empty : it->second.names;
}

Match Catalog::resolve(std::string_view path) const
{
    checkpoint();
    Match match;
    match.key = normalize_path(path, impl_->options.root);
    match.hash = path_hash(match.key, impl_->options.root);
    const auto found = impl_->index.find(match.hash);
    if (found == impl_->index.end() || found->second.indices.empty())
    {
        match.status = "missing";
        return match;
    }
    const auto& bucket = found->second;
    match.candidates = bucket.indices;
    if (bucket.collision || (!bucket.first_key.empty() && bucket.first_key != match.key))
    {
        match.status = "hash-collision";
        return match;
    }
    const auto count = match.candidates.size();
    const auto last = match.candidates.back();
    if (count > 1 && (!impl_->options.prefer_last ||
        entries()[last].mount == entries()[match.candidates[count - 2]].mount))
    {
        match.status = "ambiguous";
        return match;
    }
    match.selected = last;
    match.status = count == 1 ? "unique" : "overlay";
    return match;
}

std::shared_ptr<const Bytes> Catalog::read(std::size_t id)
{
    checkpoint();
    auto& p = *impl_;
    const auto path = p.validate(id);
    if (const auto hit = p.cache.find(id); hit != p.cache.end())
    {
        return hit->second;
    }
    const auto& entry = p.entries.at(id);
    std::ifstream loose;
    if (p.mounts[entry.mount].source != Source::Pak)
    {
        loose.open(path, std::ios::binary);
        if (!loose)
        {
            throw std::runtime_error("Cannot open loose resource.");
        }
    }
    auto& file = loose.is_open() ? loose : p.archives[entry.mount].stream;
    auto bytes = std::make_shared<const Bytes>(detail::read_entry(file, entry, p.options));
    p.validate(id);
    checkpoint();
    if (bytes->size() <= p.options.cache_bytes && p.options.cache_bytes)
    {
        while (p.cached_bytes + bytes->size() > p.options.cache_bytes || p.fifo.size() >= 256)
        {
            p.cached_bytes -= p.cache.at(p.fifo.front())->size();
            p.cache.erase(p.fifo.front());
            p.fifo.pop_front();
        }
        p.cache.emplace(id, bytes);
        p.fifo.push_back(id);
        p.cached_bytes += bytes->size();
    }
    return bytes;
}

bool Catalog::contains_output(const fs::path& output) const
{
    auto parent = fs::canonical(fs::absolute(output).parent_path());
    for (;;)
    {
        for (const auto& m : impl_->mounts)
        {
            if (m.source != Source::Pak && fs::equivalent(parent, m.path))
            {
                return true;
            }
        }
        if (parent == parent.root_path())
        {
            return false;
        }
        parent = parent.parent_path();
    }
}
} // namespace reclone::resource
