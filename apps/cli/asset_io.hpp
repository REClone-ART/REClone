#pragma once
#include "staged_output.hpp"
#include "user_io.hpp"
#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace reclone::cli
{
inline unsigned asset_index(std::string_view text)
{
    unsigned v{};
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, v);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::runtime_error("Expected an unsigned decimal integer.");
    return v;
}

template<class Check>
void publish_asset(const std::filesystem::path& path, std::span<const std::byte> bytes, Check check)
{
    auto raw = std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    publish_verified(path, raw, [&](const auto& staged) {
        const auto reopened = user_io::read_file(staged, bytes.size());
        if (!std::ranges::equal(reopened, raw)) throw std::runtime_error("Staged content changed.");
        check(std::as_bytes(std::span(reopened)));
    });
}

int handle_cfil(int argc, char* argv[]);
int handle_tex(int argc, char* argv[]);
int handle_mmtrs(int argc, char* argv[]);
int handle_mmtr(int argc, char* argv[]);
std::uint32_t sf6_suffix(std::string_view name, std::string_view extension);
} // namespace reclone::cli
