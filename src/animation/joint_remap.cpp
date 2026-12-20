#include "reclone/animation/joint_remap.hpp"
#include "reclone/core/binary_reader.hpp"
#include "reclone/resource/legacy_directories.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <iterator>
#include <stdexcept>

namespace reclone::animation
{
namespace
{
using core::BinaryReader;
constexpr Quaternion identity{0, 0, 0, 1};
constexpr double degrees = 180 / std::numbers::pi;

void require(bool valid)
{
    if (!valid)
        throw std::runtime_error("Invalid or unsupported RE2 joint remap.");
}

double scalar(BinaryReader &r)
{
    auto x = r.read_f32();
    require(std::isfinite(x));
    return x;
}

Quaternion quaternion(BinaryReader &r)
{
    Quaternion q{};
    for (auto &x : q)
        x = r.read_f32();
    return q;
}

// Row-vector basis, shared by cone offsets and XYZ Euler drivers.
using Matrix = std::array<double, 9>;
Matrix basis(Quaternion q)
{
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    const double n = x * x + y * y + z * z + w * w;
    require(std::abs(n - 1) < .0001);
    const double k = 2 / n;
    return {1 - k * (y * y + z * z), k * (x * y + z * w),     k * (x * z - y * w),
            k * (x * y - z * w),     1 - k * (x * x + z * z), k * (y * z + x * w),
            k * (x * z + y * w),     k * (y * z - x * w),     1 - k * (x * x + y * y)};
}

double angle(const Matrix &r, unsigned axis)
{
    require(axis < 3);
    const auto s = std::clamp(r[2], -1., 1.);
    if (axis == 1)
        return -std::asin(s) * degrees;
    if (std::abs(s) == 1)
        return axis == 0 ? -s * std::atan2(r[3], r[4]) * degrees : 0.;
    return (axis == 0 ? std::atan2(r[5], r[8]) : std::atan2(r[1], r[0])) * degrees;
}

double curve(double t, unsigned mode, double start, double end)
{
    t = std::clamp(t, 0., 1.);
    if (mode == 3)
        t = t * t * (3 - 2 * t);
    else
        require(mode == 0);
    return start + (end - start) * t;
}
} // namespace

JointEvaluation evaluate_re2_remap(std::span<const std::byte> file, const render::LegacySkinnedModel &mesh,
                                   const std::map<std::string, Quaternion> &deltas)
{
    // Reuse directory bounds and counts. Check the additional v11 contracts
    // locally so directory-only inspection still accepts other flag combinations.
    const auto directory = resource::read_re2_joint_directory(file);
    std::map<std::string, std::size_t> ids;
    for (std::size_t i = 0; i < mesh.bones.size(); ++i)
        require(ids.emplace(mesh.bones[i].name, i).second);
    std::vector<Matrix> rotations(mesh.bones.size(), basis(identity));
    for (const auto &[name, q] : deltas)
    {
        require(ids.contains(name));
        rotations[ids.at(name)] = basis(q);
    }
    BinaryReader header(file);
    header.seek(80);
    const auto inputs = header.read_u64(), outputs = header.read_u64();
    // Names may follow the input table or lie between driver arrays.
    // Exclude every fixed record before scanning for a terminator.
    std::map<std::uint64_t, std::uint64_t> occupied{{0, inputs + 64 * directory.inputs},
                                                    {outputs, outputs + 56 * directory.outputs}};
    for (unsigned i = 0; i < directory.outputs; ++i)
    {
        header.seek(outputs + i * 56);
        auto cones = header.read_u64(), drivers = header.read_u64();
        header.skip(16);
        auto a = header.read_u8(), b = header.read_u8();
        if (a)
            require(occupied.emplace(cones, cones + 12 * a).second);
        if (b)
            require(occupied.emplace(drivers, drivers + 64 * b).second);
    }
    std::uint64_t last = 0;
    for (const auto &[start, end] : occupied)
    {
        require(start >= last && end <= file.size());
        last = end;
    }
    auto joint = [&](std::uint64_t at) {
        const auto next = occupied.upper_bound(at);
        require(at >= std::prev(next)->second && at < file.size() && at % 2 == 0);
        BinaryReader text(file.first(next == occupied.end() ? file.size() : next->first));
        text.seek(at);
        std::string name;
        for (;;)
        {
            auto c = text.read_u16();
            if (!c)
                break;
            require(c >= 32 && c < 127 && name.size() < 1024);
            name += static_cast<char>(c);
        }
        require(ids.contains(name));
        return ids.at(name);
    };
    JointEvaluation result;
    for (unsigned i = 0; i < directory.inputs; ++i)
    {
        BinaryReader input(file);
        input.seek(inputs + i * 64 + 8);
        const auto id = joint(input.read_u64()), parent = joint(input.read_u64());
        require(mesh.bones[id].parent == static_cast<int>(parent));
        const auto offset = basis(quaternion(input));
        input.skip(12);
        const double half = scalar(input);
        const auto axis = input.read_u8();
        input.skip(1);
        require(half > 0 && axis < 6 && input.read_u8() == 1);
        // An actual parent and BasePose remove the common bind and parent
        // rotations from the dot product. Reversing both axes has no effect.
        double dot = 0;
        for (unsigned j = 0; j < 3; ++j)
        {
            const auto k = (axis % 3) * 3 + j;
            dot += offset[k] * rotations[id][k];
        }
        require(dot > -1.); // Opposite-axis boundary has no trusted retail control.
        result.cone_values.push_back(
            static_cast<float>(std::max(0., 1 - std::acos(std::min(1., dot)) / half)));
    }
    for (unsigned i = 0; i < directory.outputs; ++i)
    {
        BinaryReader output(file);
        output.seek(outputs + i * 56);
        const auto cones = output.read_u64(), joints = output.read_u64();
        const auto target = joint(output.read_u64());
        output.skip(8);
        const unsigned a = output.read_u8(), b = output.read_u8();
        require((a || b) && output.read_u8() == 1);
        const auto element = output.read_u8(), mode = output.read_u8(), axis = output.read_u8(),
                   order = output.read_u8();
        require(element <= 2 && mode == 0 && axis <= 2 && (order == 0 || order == 4) &&
                output.read_u8() == 0 && quaternion(output) == identity);
        double total = 0;
        for (unsigned j = 0; j < a; ++j)
        {
            BinaryReader row(file);
            row.seek(cones + 12 * j);
            const auto start = scalar(row), end = scalar(row);
            const auto interpolation = row.read_u8(), id = row.read_u8();
            total += curve(result.cone_values.at(id), interpolation, start, end);
        }
        for (unsigned j = 0; j < b; ++j)
        {
            BinaryReader row(file);
            row.seek(joints + 64 * j);
            const auto id = joint(row.read_u64());
            row.skip(4);
            const auto low = scalar(row);
            row.skip(4);
            const auto high = scalar(row), start = scalar(row);
            row.skip(4);
            const auto end = scalar(row);
            require(low != high && row.read_u8() == 1 && row.read_u8() == 1);
            const auto driver_axis = row.read_u8();
            require(row.read_u8() == 0 && row.read_u8() == 0);
            row.skip(3);
            require(quaternion(row) == identity);
            total += curve((angle(rotations[id], driver_axis) - low) / (high - low), 0, start, end);
        }
        // Translation in metres, rotation in radians, scale relative to one.
        if (element == 0)
            total /= 100;
        else if (element == 1)
            total /= degrees;
        else
            total += 1. - a - b;
        const auto value = static_cast<float>(total);
        require(std::isfinite(value));
        result.outputs.push_back({mesh.bones[target].name, element, axis, order, value});
    }
    return result;
}
} // namespace reclone::animation
