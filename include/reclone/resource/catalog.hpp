#pragma once

#include "reclone/resource/path.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::resource
{
enum class Source { Stm, Pak, X64 };
enum class Codec { Stored, Deflate, Zstd };

struct Mount
{
    Source source;
    std::filesystem::path path;
};

struct Options
{
    std::optional<std::filesystem::path> names;
    bool prefer_last = false;
    std::size_t max_bytes = 64u << 20;
    std::size_t cache_bytes = 32u << 20;
    std::stop_token stop;
    PathRoot root = PathRoot::Stm;
};

struct Entry
{
    std::size_t mount;
    std::uint64_t hash;
    std::string spelling; // loose files only, relative to the selected native root
    std::uint64_t offset;
    std::uint64_t stored_size;
    std::uint64_t size;
    Codec codec;
    std::uint64_t checksum; // retained archive word, not an integrity guarantee
    std::uint64_t attributes{}; // full PAK entry word, zero for loose files
};

struct Match
{
    std::string key;
    std::uint64_t hash;
    std::vector<std::size_t> candidates;
    std::optional<std::size_t> selected;
    std::string status;
};

using Bytes = std::vector<std::uint8_t>;

// A read-only session over trusted, stationary local mounts. Archive handles
// and the bounded FIFO cache belong to this session. Use from one thread.
class Catalog
{
public:
    explicit Catalog(std::vector<Mount> mounts, Options options = {},
                     std::string name_list = {});
    ~Catalog();
    Catalog(const Catalog&) = delete;
    Catalog& operator=(const Catalog&) = delete;

    [[nodiscard]] const std::vector<Entry>& entries() const;
    [[nodiscard]] const std::vector<std::string>& names(std::uint64_t hash) const;
    [[nodiscard]] std::size_t duplicate_names() const;
    [[nodiscard]] std::size_t unmatched_names() const;
    [[nodiscard]] std::uint32_t fingerprint(std::size_t mount) const;
    [[nodiscard]] Match resolve(std::string_view path) const;
    [[nodiscard]] std::shared_ptr<const Bytes> read(std::size_t index);
    [[nodiscard]] bool contains_output(const std::filesystem::path& output) const;
    void checkpoint() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace reclone::resource
