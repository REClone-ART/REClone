#include "reclone/resource/sound_index.hpp"

#include <nlohmann/json.hpp>
#include <zlib.h>

#include <limits>
#include <stdexcept>
#include <utility>

namespace reclone::resource
{
namespace
{
using Json = nlohmann::json;

std::string unpack(std::string_view bytes, std::size_t expected)
{
    if (bytes.empty() || bytes.size() > (32u << 20) || !expected || expected > (160u << 20))
        throw std::runtime_error("Sound index exceeds the input or output budget.");

    // Leave one spare byte to distinguish excess output from a full buffer.
    std::string text(expected + 1, '\0');
    z_stream stream{};
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(bytes.data()));
    stream.avail_in = static_cast<uInt>(bytes.size());
    stream.next_out = reinterpret_cast<Bytef*>(text.data());
    stream.avail_out = static_cast<uInt>(text.size());
    if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK)
        throw std::runtime_error("Cannot initialize the gzip reader.");
    const auto status = inflate(&stream, Z_FINISH);
    const bool complete = status == Z_STREAM_END && !stream.avail_in && stream.total_out == expected;
    if (inflateEnd(&stream) != Z_OK || !complete)
        throw std::runtime_error("Invalid sound index gzip stream or length.");
    text.resize(expected);
    return text;
}

// The largest index expands to over 140 MB. Read only the top-level identity,
// counts, event records and the requested source's indices. Do not construct a
// JSON object tree for hundreds of thousands of unrelated media references.
class SoundReader : public nlohmann::json_sax<Json>
{
public:
    explicit SoundReader(std::optional<std::uint32_t> source)
        : requested_(source ? std::to_string(*source) : std::string{}) {}

    bool key(string_t& key) override
    {
        if (depth_ == 1) section_ = key;
        if (depth_ == 2 && section_ == "banks") ++result_.bank_count;
        if (depth_ == 2 && section_ == "source_events")
        {
            ++result_.source_count;
            selected_ = !requested_.empty() && key == requested_;
            if (selected_) result_.found = true;
        }
        return true;
    }

    bool start_object(std::size_t) override { return ++depth_ <= 128; }
    bool end_object() override { --depth_; return true; }
    bool start_array(std::size_t) override
    {
        ++depth_;
        if (depth_ == 3 && section_ == "source_event_records")
        {
            bank_.clear();
            event_.reset();
        }
        return depth_ <= 128;
    }

    bool string(string_t& value) override
    {
        if (depth_ == 1 && section_ == "game") game_ = value;
        if (depth_ == 3 && section_ == "source_event_records") bank_ = value;
        return true;
    }

    bool number_unsigned(number_unsigned_t value) override
    {
        if (depth_ == 1 && section_ == "schema") schema_ = value;
        if (depth_ == 3 && section_ == "source_event_records")
        {
            if (value > std::numeric_limits<std::uint32_t>::max()) return false;
            event_ = static_cast<std::uint32_t>(value);
        }
        if (depth_ == 3 && section_ == "source_events" && selected_)
        {
            if (value >= max_records || indices_.size() >= max_records) return false;
            indices_.push_back(static_cast<std::size_t>(value));
        }
        return true;
    }

    bool end_array() override
    {
        if (depth_ == 3 && section_ == "source_event_records")
        {
            if (bank_.empty() || !event_ || result_.record_count >= max_records) return false;
            ++result_.record_count;
            if (!requested_.empty()) records_.push_back({std::move(bank_), *event_});
        }
        --depth_;
        return true;
    }

    SoundIndexResult finish(std::string_view game)
    {
        if (schema_ != 11 || game_.empty() || game_ != game ||
            !result_.bank_count || !result_.record_count || !result_.source_count)
            throw std::runtime_error("Wrong game or unsupported sound index schema.");
        for (auto index : indices_) result_.events.push_back(records_.at(index));
        return std::move(result_);
    }

    bool null() override { return true; }
    bool boolean(bool) override { return true; }
    bool binary(binary_t&) override { return false; }
    bool number_integer(number_integer_t) override { return true; }
    bool number_float(number_float_t, const string_t&) override { return true; }
    bool parse_error(std::size_t, const std::string&, const nlohmann::detail::exception&) override
    {
        return false;
    }

private:
    static constexpr std::size_t max_records = 1u << 20;
    std::size_t depth_ = 0;
    number_unsigned_t schema_ = 0;
    std::string requested_, section_, game_, bank_;
    std::optional<std::uint32_t> event_;
    bool selected_ = false;
    std::vector<SoundEvent> records_;
    std::vector<std::size_t> indices_;
    SoundIndexResult result_;
};
} // namespace

SoundIndexResult inspect_sound_index(std::string_view compressed, std::size_t expected_size,
                                    std::string_view game, std::optional<std::uint32_t> source)
{
    SoundReader reader(source);
    if (!Json::sax_parse(unpack(compressed, expected_size), &reader))
        throw std::runtime_error("Invalid sound index JSON or record.");
    return reader.finish(game);
}
} // namespace reclone::resource
