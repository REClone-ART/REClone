#include "reclone/render/software_renderer.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace reclone::render
{
namespace
{
using V = Position;
using UV = std::array<float, 2>;
using Color = std::array<float, 4>;
constexpr float empty = -std::numeric_limits<float>::infinity();
V operator+(V a, V b)
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
V operator-(V a, V b)
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
V operator*(V a, float s)
{
    return {a[0] * s, a[1] * s, a[2] * s};
}
float dot(V a, V b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
V cross(V a, V b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
V unit(V a)
{
    const float s = dot(a, a);
    if (!std::isfinite(s))
        throw std::runtime_error("Invalid render direction.");
    return s > 1e-14f ? a * (1.f / std::sqrt(s)) : V{};
}
float sat(float x)
{
    return std::clamp(x, 0.f, 1.f);
}
float linear(float v)
{
    return v <= .04045f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f);
}
std::uint8_t display(float v)
{
    v = sat(v);
    return static_cast<std::uint8_t>(
        std::lround(255 * (v <= .0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.f / 2.4f) - .055f)));
}

struct View
{
    V right, up, eye;
    float scale, ox, oy;
    unsigned width, height;
    V project(V p) const { return {ox + scale * dot(p, right), oy - scale * dot(p, up), dot(p, eye)}; }
};

View fit(const Re2StaticModel &model, V eye, unsigned width, unsigned height)
{
    eye = unit(eye);
    const V right = unit(cross({0, 1, 0}, eye)), up = cross(eye, right);
    if (dot(right, right) < .5f)
        throw std::runtime_error("Degenerate camera or light direction.");
    float x0 = -empty, x1 = empty, y0 = -empty, y1 = empty;
    for (const auto &p : model.positions)
    {
        const float x = dot(p, right), y = dot(p, up);
        if (!std::isfinite(x) || !std::isfinite(y))
            throw std::runtime_error("Nonfinite projection.");
        x0 = std::min(x0, x);
        x1 = std::max(x1, x);
        y0 = std::min(y0, y);
        y1 = std::max(y1, y);
    }
    const float scale = .84f / std::max((x1 - x0) / width, (y1 - y0) / height);
    if (!(scale > 0 && std::isfinite(scale)))
        throw std::runtime_error("Empty projection.");
    return {right,
            up,
            eye,
            scale,
            width * .5f - scale * (x0 + x1) * .5f,
            height * .49f + scale * (y0 + y1) * .5f,
            width,
            height};
}

Color sample(const LegacyTexture *tex, UV uv, Color fallback)
{
    if (!tex)
        return fallback;
    if (!std::isfinite(uv[0]) || !std::isfinite(uv[1]))
        throw std::runtime_error("Invalid texture coordinates.");
    const auto &m = tex->levels.at(0);
    if (!m.width || !m.height || m.width > 4096 || m.height > 4096 ||
        m.rgba.size() != std::size_t{m.width} * m.height * 4)
        throw std::runtime_error("Invalid texture buffer.");
    float x = (uv[0] - std::floor(uv[0])) * m.width - .5f;
    float y = (uv[1] - std::floor(uv[1])) * m.height - .5f;
    int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    x -= x0;
    y -= y0;
    Color value{};
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i)
        {
            const unsigned col = (x0 + i + int(m.width)) % m.width;
            const unsigned row = (y0 + j + int(m.height)) % m.height;
            const float weight = (i ? x : 1 - x) * (j ? y : 1 - y);
            for (unsigned k = 0; k < 4; ++k)
            {
                const float v = m.rgba[(row * m.width + col) * 4 + k] / 255.f;
                value[k] += weight * (k < 3 && tex->srgb() ? linear(v) : v);
            }
        }
    return value;
}

struct Surface
{
    const LegacyTexture *color, *normal;
    V tint;
    float metal, rough;
};

Surface material(const Re2StaticModel &model, const Re2MaterialTextures &maps, unsigned index)
{
    const auto &params = model.materials.at(index).parameters;
    auto value = [&](const char *name, unsigned k) {
        const auto it = params.find(name);
        if (it == params.end())
            return 1.f;
        const float v = it->second.at(k);
        if (!std::isfinite(v))
            throw std::runtime_error("Invalid material parameter.");
        return sat(v);
    };
    const auto &slots = maps.material_slots.at(index);
    auto tex = [&](const char *slot) -> const LegacyTexture * {
        auto it = slots.find(slot);
        return it == slots.end() ? nullptr : &maps.textures.at(it->second).texture;
    };
    return {tex("BaseMetalMap"),
            tex("NormalRoughnessMap"),
            {value("BaseColor", 0), value("BaseColor", 1), value("BaseColor", 2)},
            value("Metallic", 0),
            value("Roughness", 0)};
}

struct Hit
{
    float z = empty;
    unsigned draw{};
    std::size_t first{};
    V weights{};
};

float edge(V a, V b, V p)
{
    return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
}

// Orthographic projection keeps the barycentric weights affine in screen space.
std::vector<Hit> raster(const Re2StaticModel &model, const View &view)
{
    std::vector<Hit> hits(view.width * view.height);
    std::vector<V> points;
    points.reserve(model.positions.size());
    for (const auto &p : model.positions)
    {
        const auto s = view.project(p);
        if (!(s[0] >= -1 && s[0] <= view.width + 1 && s[1] >= -1 && s[1] <= view.height + 1 &&
              std::isfinite(s[2])))
            throw std::runtime_error("Invalid projected point.");
        points.push_back(s);
    }
    std::size_t budget = 500000000;
    for (unsigned id = 0; id < model.draws.size(); ++id)
    {
        const auto &d = model.draws[id];
        if (d.index_count % 3 || d.first_index > model.indices.size() ||
            d.index_count > model.indices.size() - d.first_index)
            throw std::runtime_error("Invalid draw range.");
        for (unsigned k = 0; k < d.index_count; k += 3)
        {
            const auto first = std::size_t{d.first_index} + k;
            auto point = [&](unsigned i) {
                return points.at(std::size_t{d.base_vertex} + model.indices[first + i]);
            };
            const V a = point(0), b = point(1), c = point(2);
            const float area = edge(a, b, c);
            if (std::abs(area) < 1e-6f)
                continue;
            const int minx = std::max(0, int(std::min({a[0], b[0], c[0]})));
            const int miny = std::max(0, int(std::min({a[1], b[1], c[1]})));
            const int maxx = std::min(int(view.width) - 1, int(std::max({a[0], b[0], c[0]})));
            const int maxy = std::min(int(view.height) - 1, int(std::max({a[1], b[1], c[1]})));
            const auto cost = std::size_t(maxx - minx + 1) * (maxy - miny + 1);
            if (cost > budget)
                throw std::runtime_error("Raster work limit exceeded.");
            budget -= cost;
            for (int y = miny; y <= maxy; ++y)
                for (int x = minx; x <= maxx; ++x)
                {
                    const V p{x + .5f, y + .5f, 0};
                    const V w{edge(b, c, p) / area, edge(c, a, p) / area, edge(a, b, p) / area};
                    if (std::min({w[0], w[1], w[2]}) < 0)
                        continue;
                    auto &hit = hits[y * view.width + x];
                    const float z = w[0] * a[2] + w[1] * b[2] + w[2] * c[2];
                    if (z > hit.z)
                        hit = {z, id, first, w};
                }
        }
    }
    return hits;
}

float shadow(V world, const View &sun, const std::vector<Hit> &depth, int radius)
{
    const auto p = sun.project(world);
    if (!(p[0] >= 0 && p[1] >= 0 && p[0] < sun.width && p[1] < sun.height))
        return 0;
    unsigned blocked = 0;
    for (int y = -radius; y <= radius; ++y)
        for (int x = -radius; x <= radius; ++x)
        {
            const int u = int(p[0]) + x, v = int(p[1]) + y;
            if (u >= 0 && v >= 0 && u < int(sun.width) && v < int(sun.height) &&
                depth[v * sun.width + u].z > p[2] + 2.5f / sun.scale)
                ++blocked;
        }
    return float(blocked) / float((2 * radius + 1) * (2 * radius + 1));
}

V shade(const Surface &surface, V n, V tangent, float sign, UV uv, V eye, V light, float visibility,
        bool use_normal)
{
    const auto albedo = sample(surface.color, uv, {.7f, .7f, .7f, 0});
    const auto bump = sample(surface.normal, uv, {.5f, .5f, 1, .65f});
    n = unit(n);
    const auto t = unit(tangent - n * dot(n, tangent));
    if (use_normal && sign != 0 && dot(t, t) > .5f)
        n = unit(t * (2 * bump[0] - 1) + cross(n, t) * ((2 * bump[1] - 1) * std::copysign(1.f, sign)) +
                 n * (2 * bump[2] - 1));
    const auto half = unit(light + eye);
    const float metal = albedo[3] * surface.metal;
    const float rough = std::clamp(bump[3] * surface.rough, .15f, 1.f);
    const float nl = sat(dot(n, light)), nv = std::max(.03f, sat(dot(n, eye))), nh = sat(dot(n, half));
    const float a2 = rough * rough * rough * rough, f = nh * nh * (a2 - 1) + 1;
    const float distribution = a2 / (3.14159265f * f * f);
    const float k = (rough + 1) * (rough + 1) / 8;
    const float spec = distribution / (4 * (nv * (1 - k) + k) * (nl * (1 - k) + k));
    const float fresnel = std::pow(1 - sat(dot(half, eye)), 5.f);
    const float sky = .5f + .5f * n[1];
    const V fill{.84f, .92f, 1.f}, lamp{1.f, .94f, .84f};
    const auto reflection = n * (2 * nv) - eye;
    const float rim = std::pow(sat(dot(reflection, unit({.5f, .7f, -.5f}))), 8.f);
    V result{};
    for (unsigned i = 0; i < 3; ++i)
    {
        const float base = albedo[i] * surface.tint[i];
        const float f0 = .04f * (1 - metal) + base * metal;
        const float F = f0 + (1 - f0) * fresnel;
        const float diffuse = base * (1 - metal) * (1 - F);
        const float ambient = diffuse * (.14f + .42f * sky) + f0 * (.14f + .59f * sky + 1.6f * rim);
        const float x = fill[i] * ambient + lamp[i] * visibility * nl * (diffuse * 1.35f + 4.25f * F * spec);
        result[i] = x / (1 + x);
    }
    return result;
}
} // namespace

Preview render_static(const Re2StaticModel &model, const Re2MaterialTextures &maps, const PreviewSettings &s)
{
    if (!s.width || !s.height || s.width > 1600 || s.height > 1200 || model.positions.empty() ||
        model.attributes.size() != model.positions.size())
        throw std::runtime_error("Invalid preview size or mesh.");
    const auto camera = fit(model, s.eye, s.width * 2, s.height * 2);
    if (camera.eye[1] < .05f)
        throw std::runtime_error("Camera must be above the ground.");
    const auto sun = fit(model, s.light, 1024, 1024);
    const auto shade_depth = raster(model, sun);
    const auto hits = raster(model, camera);
    Preview result{s.width, s.height, std::vector<std::uint8_t>(s.width * s.height * 3), 0, {}};
    std::vector<Surface> materials;
    for (unsigned i = 0; i < model.materials.size(); ++i)
        materials.push_back(material(model, maps, i));
    result.samples_by_material.resize(materials.size());
    for (unsigned y = 0; y < camera.height; y += 2)
        for (unsigned x = 0; x < camera.width; x += 2)
        {
            V color{};
            for (unsigned j = 0; j < 2; ++j)
                for (unsigned i = 0; i < 2; ++i)
                {
                    const auto &hit = hits[(y + j) * camera.width + x + i];
                    if (hit.z == empty)
                    {
                        const V p = camera.right * ((x + i + .5f - camera.ox) / camera.scale) +
                                    camera.up * ((camera.oy - y - j - .5f) / camera.scale);
                        const V ground = p + camera.eye * ((model.minimum[1] - p[1]) / camera.eye[1]);
                        float gray = .85f - .19f * float(y) / camera.height;
                        gray *= 1 - .36f * shadow(ground, sun, shade_depth, 4);
                        color = color + V{gray * .96f, gray * .98f, gray};
                        continue;
                    }
                    const auto &draw = model.draws[hit.draw];
                    V n{}, t{}, pos{};
                    UV uv{};
                    float sign = 0;
                    for (unsigned a = 0; a < 3; ++a)
                    {
                        const auto v = std::size_t{draw.base_vertex} + model.indices[hit.first + a];
                        const auto &attr = model.attributes[v];
                        const float w = hit.weights[a];
                        n = n + attr.normal * w;
                        t = t + attr.tangent * w;
                        pos = pos + model.positions[v] * w;
                        sign += attr.handedness() * w;
                        for (unsigned b = 0; b < 2; ++b)
                            uv[b] += attr.uv0[b] * w;
                    }
                    const float visibility = 1 - .86f * shadow(pos, sun, shade_depth, 1);
                    color = color + shade(materials.at(draw.material_slot), n, t, sign, uv, camera.eye,
                                          sun.eye, visibility, s.normal_mapping);
                    ++result.visible_samples;
                    ++result.samples_by_material[draw.material_slot];
                }
            const auto offset = ((y / 2) * s.width + x / 2) * 3;
            for (unsigned c = 0; c < 3; ++c)
                result.rgb[offset + c] = display(color[c] * .25f);
        }
    return result;
}
} // namespace reclone::render
