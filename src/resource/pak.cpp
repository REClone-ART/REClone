#include "pak.hpp"

#include "reclone/core/binary_reader.hpp"

#include <zlib.h>
#include <zstd.h>

#include <algorithm>
#include <array>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>

namespace reclone::resource::detail
{
namespace
{
constexpr std::size_t chunk = 64 * 1024;
constexpr std::uint64_t plain_deflate = 0x1;
constexpr std::uint64_t shared_deflate = 0x801;
constexpr std::uint64_t standalone_deflate = 0x1001;

// Accept only observed whole words. Other attributes can change how a
// payload is stored even when the low nibble names a familiar codec.
Codec entry_codec(std::uint64_t attributes, std::uint32_t row)
{
    switch (attributes)
    {
    case 0: return Codec::Stored;
    case plain_deflate:
    case shared_deflate:
    case standalone_deflate: return Codec::Deflate;
    case 2: return Codec::Zstd;
    default:
        throw std::runtime_error("Unsupported PAK attributes at row " + std::to_string(row));
    }
}

void seek(std::ifstream& file, std::uint64_t offset)
{
    file.clear();
    if (offset > static_cast<std::uint64_t>((std::numeric_limits<std::streamoff>::max)()) ||
        !file.seekg(static_cast<std::streamoff>(offset)))
    {
        throw std::runtime_error("Invalid resource offset.");
    }
}

void read_exact(std::ifstream& file, std::span<std::uint8_t> bytes)
{
    if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
    {
        throw std::runtime_error("Short resource read.");
    }
}

struct Inflater
{
    z_stream state{};
    Inflater()
    {
        if (inflateInit2(&state, -MAX_WBITS) != Z_OK)
        {
            throw std::runtime_error("Cannot initialize raw DEFLATE.");
        }
    }
    ~Inflater() { inflateEnd(&state); }
};

class Decoder
{
public:
    explicit Decoder(Codec codec)
    {
        if (codec == Codec::Deflate)
        {
            inflater_.emplace();
        }
        else
        {
            zstd_.reset(ZSTD_createDCtx());
            if (!zstd_ || ZSTD_isError(ZSTD_DCtx_setParameter(zstd_.get(), ZSTD_d_windowLogMax, 23)))
            {
                throw std::runtime_error("Cannot bound the Zstandard decoder window.");
            }
        }
    }

    // Consume a bounded slice and return the bytes produced and stream end.
    std::pair<std::size_t, bool> decode(std::span<std::uint8_t>& input,
                                        std::span<std::uint8_t> output)
    {
        if (inflater_)
        {
            auto& state = inflater_->state;
            state.next_in = input.data();
            state.avail_in = static_cast<uInt>(input.size());
            state.next_out = output.data();
            state.avail_out = static_cast<uInt>(output.size());
            const int status = inflate(&state, Z_NO_FLUSH);
            if (status != Z_OK && status != Z_STREAM_END)
            {
                throw std::runtime_error("Invalid or truncated raw DEFLATE entry.");
            }
            input = input.last(state.avail_in);
            return {output.size() - state.avail_out, status == Z_STREAM_END};
        }

        ZSTD_inBuffer in{input.data(), input.size(), 0};
        ZSTD_outBuffer out{output.data(), output.size(), 0};
        const auto status = ZSTD_decompressStream(zstd_.get(), &out, &in);
        if (ZSTD_isError(status))
        {
            throw std::runtime_error("Invalid or unsupported Zstandard entry.");
        }
        input = input.subspan(in.pos);
        return {out.pos, status == 0};
    }

private:
    std::optional<Inflater> inflater_;
    std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> zstd_{nullptr, ZSTD_freeDCtx};
};
} // namespace

void checkpoint(std::stop_token stop)
{
    if (stop.stop_requested())
    {
        throw std::runtime_error("Resource operation cancelled.");
    }
}

std::uint32_t index_pak(std::ifstream& file, std::uint64_t length, std::size_t mount,
                        std::vector<Entry>& entries, std::stop_token stop)
{
    std::array<std::uint8_t, 16> header{};
    seek(file, 0);
    read_exact(file, header);
    core::BinaryReader h(std::as_bytes(std::span(header)));
    if (h.read_u32() != 0x414b504b || h.read_u8() != 4 || h.read_u8() != 0 ||
        h.read_u16() != 0)
    {
        throw std::runtime_error("Expected KPKA 4.0 with zero feature flags.");
    }
    const auto count = h.read_u32();
    const auto fingerprint = h.read_u32();
    constexpr std::size_t stride = 48;
    if (count > max_entries - entries.size() || length < header.size() ||
        count > (length - header.size()) / stride)
    {
        throw std::runtime_error("Invalid PAK entry count or index extent.");
    }
    if (length >= 32)
    {
        seek(file, length - 32);
        std::array<std::uint8_t, 8> footer{};
        read_exact(file, footer);
        core::BinaryReader f(std::as_bytes(std::span(footer)));
        if (f.read_u32() == 0x555de17a && f.read_u32() == 1)
        {
            throw std::runtime_error("Embedded child PAKs are unsupported.");
        }
    }

    seek(file, header.size());
    const auto data_start = header.size() + stride * count;
    std::vector<std::size_t> payloads;
    payloads.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i)
    {
        checkpoint(stop);
        std::array<std::uint8_t, stride> record{};
        read_exact(file, record);
        core::BinaryReader row(std::as_bytes(std::span(record)));
        const auto hash = row.read_u64();
        const auto offset = row.read_u64();
        const auto stored = row.read_u64();
        const auto decoded = row.read_u64();
        const auto attributes = row.read_u64();
        const auto checksum = row.read_u64();
        const auto codec = entry_codec(attributes, i);
        if ((decoded >> 63) || (stored >> 63) || (offset >> 63) ||
            offset < data_start || offset > length || stored > length - offset ||
            (codec == Codec::Stored ? stored != decoded : stored == 0))
        {
            throw std::runtime_error("Invalid PAK range or size at row " + std::to_string(i));
        }
        if (stored)
        {
            payloads.push_back(entries.size());
        }
        entries.push_back({mount, hash, {}, offset, stored, decoded, codec, checksum, attributes});
    }
    // Validate this mount in offset order without reordering catalog IDs.
    // At an equal offset the 0x1 owner sorts before all its 0x801 aliases.
    std::sort(payloads.begin(), payloads.end(), [&](std::size_t a, std::size_t b) {
        return std::pair{entries[a].offset, entries[a].attributes} <
               std::pair{entries[b].offset, entries[b].attributes};
    });
    const Entry* owner = nullptr;
    for (const auto index : payloads)
    {
        checkpoint(stop);
        const auto& entry = entries[index];
        if (entry.attributes == shared_deflate)
        {
            if (!owner || owner->attributes != plain_deflate || entry.offset != owner->offset ||
                entry.stored_size != owner->stored_size || entry.size != owner->size ||
                entry.checksum != owner->checksum)
            {
                throw std::runtime_error("Shared PAK entry has no matching DEFLATE payload.");
            }
            continue;
        }
        if (owner && entry.offset < owner->offset + owner->stored_size)
        {
            throw std::runtime_error("Overlapping PAK payloads are unsupported.");
        }
        owner = &entry;
    }
    return fingerprint;
}

Bytes read_entry(std::ifstream& file, const Entry& entry, const Options& options)
{
    checkpoint(options.stop);
    if (entry.size > options.max_bytes || entry.stored_size > options.max_bytes)
    {
        throw std::runtime_error("Stored or decoded resource exceeds the byte limit.");
    }
    seek(file, entry.offset);
    auto remaining = static_cast<std::size_t>(entry.stored_size);
    const auto expected = static_cast<std::size_t>(entry.size);
    Bytes bytes;
    bytes.reserve(expected);
    if (entry.codec == Codec::Stored)
    {
        bytes.resize(expected);
        for (std::size_t pos = 0; pos < expected; pos += chunk)
        {
            checkpoint(options.stop);
            read_exact(file, std::span(bytes).subspan(pos, std::min(chunk, expected - pos)));
        }
        return bytes;
    }

    Decoder decoder(entry.codec);
    std::array<std::uint8_t, chunk> buffer{}, decoded{};
    std::span<std::uint8_t> input;
    bool first = true;
    for (;;)
    {
        checkpoint(options.stop);
        if (input.empty() && remaining)
        {
            input = std::span(buffer).first(std::min(chunk, remaining));
            read_exact(file, input);
            remaining -= input.size();
            if (first && entry.codec == Codec::Zstd &&
                (input.size() < 4 || core::BinaryReader(std::as_bytes(input)).read_u32() != 0xfd2fb528))
            {
                throw std::runtime_error("Expected a single standard Zstandard frame.");
            }
            first = false;
        }
        const auto available = input.size();
        const auto [produced, done] = decoder.decode(input, decoded);
        if (produced > expected - bytes.size())
        {
            throw std::runtime_error("Decompressed data exceeds the declared size.");
        }
        bytes.insert(bytes.end(), decoded.data(), decoded.data() + produced);
        if (done)
        {
            if (remaining || !input.empty() || bytes.size() != expected)
            {
                throw std::runtime_error("Trailing compressed input or decoded size mismatch.");
            }
            return bytes;
        }
        if (!produced && input.size() == available)
        {
            throw std::runtime_error("Truncated or stalled compressed stream.");
        }
    }
}
} // namespace reclone::resource::detail
