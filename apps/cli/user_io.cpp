#include "user_io.hpp"
#include "sha256.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace reclone::cli::user_io
{
std::vector<std::uint8_t> read_file(const Path& path, std::size_t limit)
{
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream)
    {
        throw std::runtime_error("Cannot open input file.");
    }
    const std::streamoff size = stream.tellg();
    if (size < 0 || static_cast<std::uint64_t>(size) > limit)
    {
        throw std::runtime_error("Invalid file length or file exceeds inspection budget.");
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    stream.seekg(0);
    if (size > 0)
    {
        stream.read(reinterpret_cast<char*>(bytes.data()), size);
    }
    if (!stream || stream.peek() != std::char_traits<char>::eof() || stream.bad())
    {
        throw std::runtime_error("Input size changed or read failed.");
    }
    return bytes;
}

std::string hex(std::uint64_t value, int width)
{
    std::ostringstream stream;
    stream << "0x" << std::hex << std::setfill('0') << std::setw(width) << value;
    return stream.str();
}

// Authenticate the exact bytes used for parsing.
rsz::schema::SchemaRegistry load_pin(const Path& path, const Pin& pin)
{
    const auto bytes = read_file(path, 128u * 1024u * 1024u);
    if (sha256(bytes) != pin.digest)
    {
        throw std::runtime_error("SHA-256 mismatch.");
    }
    rsz::schema::SchemaLoadOptions options;
    options.format = pin.format;
    auto loaded = rsz::schema::SchemaLoader{}.load(
        {reinterpret_cast<const char*>(bytes.data()), bytes.size()}, options
    );
    if (!loaded.succeeded())
    {
        throw std::runtime_error(loaded.error_message);
    }

    return std::move(*loaded.registry);
}

const Pin& rank_pin()
{
    // Do not silently adopt new labels or ordering when a manifest advances.
    constexpr std::string_view validated =
        "7f4da94514619026e756a1a1313d5f24a0bf92def9d27a28ac5484ff1e402eb2";
    for (const auto& pin : pins)
    {
        if (pin.format == SchemaFormat::Reasy && pin.variant == "re3-legacy" &&
            pin.digest == validated)
        {
            return pin;
        }
    }
    throw std::runtime_error("RE3 rank layout requires revalidation for this manifest.");
}
} // namespace reclone::cli::user_io
