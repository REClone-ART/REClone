#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace reclone::rsz::detail
{
// Check a path's storage without decoding text. Each start must have a
// two-byte zero terminator on its own code-unit boundary within the pool.
// Cache the last terminator for each parity to bound work on aliased paths.
class StringPool
{
public:
    StringPool(std::span<const std::uint8_t> bytes, std::size_t start, std::size_t end)
        : bytes_(bytes), start_(start), end_(end) {}

    bool accepts(std::uint64_t offset)
    {
        if (offset == 0)
        {
            return true; // absent path, as handled by REasy
        }
        if (offset < start_ || offset >= end_)
        {
            return false;
        }
        auto& last = last_zero_[offset % 2];
        if (!last)
        {
            last = 0;
            for (auto cursor = end_; cursor >= start_ + 2; --cursor)
            {
                const auto i = cursor - 2;
                if (i % 2 == offset % 2 && bytes_[i] == 0 && bytes_[i + 1] == 0)
                {
                    last = i;
                    break;
                }
            }
        }
        return offset <= *last;
    }

private:
    std::span<const std::uint8_t> bytes_;
    std::size_t start_;
    std::size_t end_;
    std::optional<std::size_t> last_zero_[2];
};
} // namespace reclone::rsz::detail
