#include "reclone/render/re2_static_model.hpp"
#include "reclone/render/tex_document.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace reclone::render;
using File = std::vector<std::byte>;
using Bytes = std::span<const std::byte>;
constexpr auto dmc = StaticProfile::Dmc5Legacy;
constexpr std::uint32_t suffix = 1808282334;
unsigned negatives = 0, mutations = 0;

void check(bool value)
{
    if (!value) throw std::logic_error("DMC5 regression failed");
}

File load(const std::filesystem::path& path)
{
    const auto size = std::filesystem::file_size(path);
    check(size && size < 4096);
    File bytes(static_cast<std::size_t>(size));
    std::ifstream input(path, std::ios::binary);
    check(bool(input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))));
    return bytes;
}

template<class Test>
void reject(Test test)
{
    try { test(); }
    catch (const std::runtime_error&) { ++negatives; return; }
    catch (const std::invalid_argument&) { ++negatives; return; }
    throw std::logic_error("Unexpected acceptance");
}

File changed(File file, std::size_t offset, std::size_t length = 1)
{
    for (std::size_t i = 0; i < length; ++i) file.at(offset + i) = std::byte{255};
    return file;
}

void test_mesh(const File& mesh, const File& mdf, bool uv1)
{
    const auto profile = static_profile(suffix, 10);
    check(profile == dmc);
    const auto read = [&](Bytes a, Bytes b) { return read_legacy_static_model(a, b, profile); };
    const auto model = read(mesh, mdf);
    check(model.has_uv1 == uv1 && model.positions.size() == 6 && model.draws.size() == 2);
    check(model.materials.size() == 2 && model.materials[0].name == "Steel");
    check(model.materials[0].textures.at("ColorMap") == "natives/x64/paint/color.tex.11");
    check(model.materials[0].master == "natives/x64/library/surface.mmtr.1808168797");
    check(model.indices == std::vector<std::uint16_t>({0, 1, 2, 0, 2, 1}));
    const auto write = [&](const auto& words) {
        return write_dmc5_static_indices(mesh, suffix, mdf, 10, words);
    };
    auto words = model.indices;
    check(write(words) == mesh);
    std::swap(words[4], words[5]);
    const auto out = write(words);
    auto expected = mesh;
    std::swap(expected[mesh.size() - 6], expected[mesh.size() - 4]);
    check(out == expected && read(out, mdf).indices == words);
    words[5] = 3;
    reject([&] { (void)write(words); });
    words.pop_back();
    reject([&] { (void)write(words); });
    check(write(model.indices) == mesh);
    reject([&] { (void)write_dmc5_static_indices(mesh, 1808312334, mdf, 10, model.indices); });
    for (std::size_t i = 0; i < mesh.size(); ++i)
        reject([&] { (void)read(Bytes(mesh).first(i), mdf); });
    for (auto off : {0, 4, 8, 16, 18, 136, 138, 142, 257, 272, 432})
        reject([&] { (void)read(changed(mesh, off), mdf); });
    for (auto off : {24, 48, 80, 96, 120, 200, 208, 232, 240, 336, 384, 392, 400})
        reject([&] { (void)read(changed(mesh, off, 8), mdf); });
    for (auto off : {264, 276, 408, 412})
        reject([&] { (void)read(changed(mesh, off, 4), mdf); });
    auto overlap = mesh;
    std::copy_n(mesh.begin() + 392, 8, overlap.begin() + 400);
    reject([&] { (void)read(overlap, mdf); });
    for (auto off : {0, 4, 6, 8, 16, 32, 48, 56, 64, 72, 144, 208})
        reject([&] { (void)read(mesh, changed(mdf, off)); });
    for (std::size_t n = 0; n < mdf.size(); ++n)
        reject([&] { (void)read(mesh, Bytes(mdf).first(n)); });
    reject([&] { (void)read(mesh, changed(mdf, 48, 8)); });
    reject([&] { (void)read(mesh, changed(mdf, 32, 4)); });
    // Accepted one-byte mutations must preserve every byte during a no-op.
    for (std::size_t i = 0; i < mesh.size(); ++i)
    {
        auto copy = mesh;
        copy[i] ^= std::byte{0x80};
        ++mutations;
        Re2StaticModel parsed{};
        try { parsed = read(copy, mdf); }
        catch (const std::runtime_error&) { continue; }
        catch (const std::invalid_argument&) { continue; }
        check(write_dmc5_static_indices(copy, suffix, mdf, 10, parsed.indices) == copy);
    }
}

void test_tex(const File& tex, unsigned format)
{
    const auto doc = read_tex(tex, 11);
    check(doc.format == format && doc.levels.size() == 2 && write_tex(doc) == tex);
    const auto pixels = decode_tex_slice(doc);
    check(pixels.width == 3 && pixels.height == 2 && pixels.rgba8.size() == 24);
    for (std::size_t i = 0; i < pixels.rgba8.size(); i += 4)
    {
        check(pixels.rgba8[i] == 255);
        check(pixels.rgba8[i + 1] == (format >= 98 ? 1 : 0));
        check(pixels.rgba8[i + 2] == (format >= 98 ? 1 : 0));
        check(pixels.rgba8[i + 3] == (format >= 98 ? 127 : 255));
    }
    const auto last = decode_tex_slice(doc, 0, 1);
    check(last.width == 1 && last.height == 1 && last.rgba8.size() == 4);
    check(last.rgba8[2] == (format >= 98 ? 254 : 0));
    reject([&] { (void)read_tex(tex, 10); });
    for (std::size_t n = 0; n < tex.size(); ++n)
        reject([&] { (void)read_tex(Bytes(tex).first(n), 11); });
    for (auto off : {0, 4, 9, 12, 14, 15, 16, 24, 28, 32, 40, 44, 48})
        reject([&] { (void)read_tex(changed(tex, off), 11); });
    auto overlap = tex;
    std::copy_n(tex.begin() + 32, 8, overlap.begin() + 48);
    reject([&] { (void)read_tex(overlap, 11); });
    reject([&] { (void)read_tex(changed(tex, 32, 8), 11); });
    auto copy = doc;
    copy.images = 2;
    reject([&] { (void)write_tex(copy); });
    copy = doc;
    copy.levels.pop_back();
    reject([&] { (void)write_tex(copy); });
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    const std::filesystem::path dir(argv[1]);
    const auto mdf = load(dir / "mdf");
    const auto mesh = load(dir / "mesh");
    test_mesh(mesh, mdf, true);
    test_mesh(load(dir / "single"), mdf, false);
    reject([] { (void)static_profile(suffix, 13); });
    reject([] { (void)static_profile(386270720, 10); });
    reject([&] { (void)read_legacy_static_model(mesh, mdf, static_cast<StaticProfile>(99)); });
    check(read_legacy_static_model(mesh, mdf, static_profile(1808312334, 10))
              .materials[0].textures.at("ColorMap").ends_with(".tex.10"));
    check(read_legacy_static_model(mesh, load(dir / "re3"), static_profile(1902042334, 13))
              .materials[0].textures.at("ColorMap").ends_with(".tex.190820018"));
    for (unsigned fmt : {71u, 72u, 80u, 98u, 99u}) test_tex(load(dir / std::to_string(fmt)), fmt);
    std::cout << "DMC5 PASS, rejections " << negatives << ", mesh mutations " << mutations << '\n';
}
