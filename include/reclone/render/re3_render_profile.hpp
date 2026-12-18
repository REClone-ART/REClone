#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reclone::render
{
struct TextureKind
{
    std::string type;
    std::string lanes; // Empty if the source did not establish a channel layout.
};

struct SurfaceTarget
{
    std::string purpose;
    unsigned index;
    std::string slot;
    std::vector<std::string> read_as;
    std::optional<unsigned> unblended_format;
    std::optional<unsigned> blended_format;
};

struct SubsurfaceLayout
{
    std::string path;
    unsigned record_bytes;
    unsigned bake_slots;
    std::size_t record_count;
};

// Load authenticated RE3 non-RT tables. No filesystem or graphics API required.
class Re3RenderProfile
{
public:
    static Re3RenderProfile parse(std::string_view textures, std::string_view surfaces,
                                  std::string_view display, std::string_view subsurface);

    [[nodiscard]] std::array<double, 3> response(std::array<std::uint8_t, 3> rgb) const;
    [[nodiscard]] const SurfaceTarget* surface(std::string_view purpose, unsigned index) const;

    std::map<std::string, TextureKind, std::less<>> kinds;
    std::vector<SurfaceTarget> targets;
    SubsurfaceLayout sss{};

private:
    std::array<std::array<double, 256>, 3> levels_{};
};
} // namespace reclone::render
