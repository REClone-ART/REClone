#include "reclone/resource/sound_index.hpp"
#include <zlib.h>

#include <stdexcept>
#include <string>

namespace
{
std::string gzip_index(const std::string& data)
{
    std::string result(1024, '\0');
    z_stream stream{};
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    stream.avail_in = static_cast<uInt>(data.size());
    stream.next_out = reinterpret_cast<Bytef*>(result.data());
    stream.avail_out = static_cast<uInt>(result.size());
    if (deflateInit2(&stream, 1, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        throw std::runtime_error("Cannot initialize test compressor.");
    const auto status = deflate(&stream, Z_FINISH);
    result.resize(stream.total_out);
    if (deflateEnd(&stream) != Z_OK || status != Z_STREAM_END)
        throw std::runtime_error("Cannot encode sound fixture.");
    return result;
}

void reject(const std::string& data, std::size_t size, std::string_view game = "TEST")
{
    try
    {
        (void)reclone::resource::inspect_sound_index(data, size, game, 3);
    }
    catch (const std::exception&)
    {
        return;
    }
    throw std::runtime_error("Unsupported sound index was accepted.");
}
} // namespace

int main()
{
    const std::string data = R"({"game":"TEST","schema":11,"banks":{"music":{}},)"
        R"("source_events":{"3":[1,0],"12":[0]},"source_event_records":[["music",0],["music",10]]})";
    const auto bytes = gzip_index(data);
    const auto result = reclone::resource::inspect_sound_index(bytes, data.size(), "TEST", 3);
    if (!result.found || result.source_count != 2 || result.events.size() != 2 ||
        result.events[0].id != 10 || result.events[1].id != 0 || result.events[0].bank != "music")
        throw std::runtime_error("Source to event resolution failed.");

    reject(bytes, data.size(), "OTHER");
    reject(bytes, data.size() - 1);
    reject(bytes, data.size() + 1);
    reject(bytes, 161u << 20);
    reject(bytes + bytes, data.size());
    reject(bytes.substr(0, bytes.size() - 1), data.size());
    auto damaged = bytes;
    damaged[damaged.size() - 8] ^= 1;
    reject(damaged, data.size());
    auto invalid = data;
    invalid[invalid.find("[1,0]") + 1] = '2';
    reject(gzip_index(invalid), invalid.size());
    return 0;
}
