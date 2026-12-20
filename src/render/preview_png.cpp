#include "reclone/render/software_renderer.hpp"
#include <zlib.h>
#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace reclone::render
{
namespace
{
using Bytes = std::vector<std::byte>;
void word(Bytes &data, std::uint32_t x)
{
    for (unsigned shift : {24, 16, 8, 0})
        data.push_back(static_cast<std::byte>((x >> shift) & 255));
}

void chunk(Bytes &data, std::string_view type, const Bytes &content)
{
    word(data, static_cast<std::uint32_t>(content.size()));
    const auto at = data.size();
    for (char c : type)
        data.push_back(static_cast<std::byte>(c));
    data.insert(data.end(), content.begin(), content.end());
    word(data, static_cast<std::uint32_t>(crc32(0, reinterpret_cast<const Bytef *>(data.data() + at),
                                                static_cast<uInt>(content.size() + 4))));
}
} // namespace

std::vector<std::byte> encode_png(const Preview &frame)
{
    if (!frame.width || !frame.height || frame.width > 4096 || frame.height > 4096 ||
        frame.rgb.size() != frame.width * frame.height * 3)
        throw std::runtime_error("Invalid RGB frame.");
    Bytes result;
    word(result, 0x89504e47);
    word(result, 0x0d0a1a0a);
    Bytes header;
    word(header, frame.width);
    word(header, frame.height);
    header.push_back(std::byte{8});
    header.push_back(std::byte{2});
    header.resize(13);
    chunk(result, "IHDR", header);
    chunk(result, "sRGB", {std::byte{0}});
    const auto stride = frame.width * 3;
    std::vector<Bytef> raw((stride + 1) * frame.height);
    for (unsigned i = 0; i < frame.height; ++i)
        std::copy_n(frame.rgb.begin() + i * stride, stride, raw.begin() + i * (stride + 1) + 1);
    auto size = compressBound(static_cast<uLong>(raw.size()));
    Bytes compressed(size);
    if (compress2(reinterpret_cast<Bytef *>(compressed.data()), &size, raw.data(),
                  static_cast<uLong>(raw.size()), 6) != Z_OK)
        throw std::runtime_error("PNG compression failed.");
    compressed.resize(size);
    chunk(result, "IDAT", compressed);
    chunk(result, "IEND", {});
    return result;
}
} // namespace reclone::render
