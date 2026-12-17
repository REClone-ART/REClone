#include "user_inspector.hpp"
#include "sha256.hpp"
#include "staged_output.hpp"
#include "user_io.hpp"

#include "reclone/user/re3_rank_export.hpp"
#include "reclone/user/re3_user_reader.hpp"

#include <nlohmann/json.hpp>

#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace reclone::cli
{
namespace
{
using namespace user_io;
using Json = nlohmann::json;
using user::RankEdit;
using user::Re3UserReader;

struct Request
{
    Path input;
    Path output;
    Path schema;
    std::string expected;
    std::optional<RankEdit> edit;
    std::optional<std::string> restore_digest;
};

[[noreturn]] void usage()
{
    throw std::invalid_argument(
        "Usage: reclone user export <file> --profile re3-legacy --rank-fields <reasy-json> "
        "--expect-sha256 <input-digest> --output <new-file>\n"
        "  [--set <instance> <ordinal> <index|-> <name> <kind> <expected-bits> <value>\n"
        "   | --restore <original-digest> <instance> <ordinal> <index|-> <name> <kind> "
        "<current-bits> <original-bits>]");
}

std::string digest(std::string_view text)
{
    if (text.size() != 64)
    {
        usage();
    }
    std::string result(text);
    for (auto& c : result)
    {
        if (c >= 'A' && c <= 'F')
        {
            c = static_cast<char>(c - 'A' + 'a');
        }
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f'))
        {
            usage();
        }
    }
    return result;
}

template<class T>
T number(std::string_view text)
{
    T value{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end)
    {
        usage();
    }
    return value;
}

std::uint32_t bits(std::string_view text, int digits)
{
    if (!text.starts_with("0x") || text.size() != static_cast<std::size_t>(digits + 2))
    {
        usage();
    }
    std::uint32_t value{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data() + 2, end, value, 16);
    if (result.ec != std::errc{} || result.ptr != end)
    {
        usage();
    }
    return value;
}

std::uint32_t encode(std::string_view kind, std::string_view value)
{
    if (kind == "S32")
    {
        return std::bit_cast<std::uint32_t>(number<std::int32_t>(value));
    }
    if (kind == "F32")
    {
        const auto f = number<float>(value);
        if (std::isfinite(f))
        {
            return std::bit_cast<std::uint32_t>(f);
        }
    }
    if (kind == "Bool" && (value == "true" || value == "false"))
    {
        return value == "true" ? 1u : 0u;
    }
    usage();
}

Request parse(int argc, char* argv[])
{
    int cursor = 3;
    auto take = [&]() -> std::string_view {
        if (cursor >= argc || !argv[cursor][0] || std::string_view(argv[cursor]).starts_with("--"))
        {
            usage();
        }
        return argv[cursor++];
    };
    Request request;
    request.input = take();
    bool profile = false;
    while (cursor < argc)
    {
        const std::string_view key = argv[cursor++];
        if (key == "--profile" && !profile && take() == "re3-legacy")
        {
            profile = true;
        }
        else if (key == "--rank-fields" && request.schema.empty())
        {
            request.schema = take();
        }
        else if (key == "--output" && request.output.empty())
        {
            request.output = take();
        }
        else if (key == "--expect-sha256" && request.expected.empty())
        {
            request.expected = digest(take());
        }
        else if ((key == "--set" || key == "--restore") && !request.edit)
        {
            if (key == "--restore")
            {
                request.restore_digest = digest(take());
            }
            auto& e = request.edit.emplace();
            e.instance = number<std::uint32_t>(take());
            e.ordinal = number<std::uint32_t>(take());
            if (const auto index = take(); index != "-")
            {
                e.element = number<std::uint32_t>(index);
            }
            e.name = take();
            e.kind = take();
            if (e.kind != "F32" && e.kind != "S32" && e.kind != "Bool")
            {
                usage();
            }
            const auto digits = e.kind == "Bool" ? 2 : 8;
            e.expected_bits = bits(take(), digits);
            const auto next = take();
            e.replacement_bits = request.restore_digest ? bits(next, digits) : encode(e.kind, next);
        }
        else
        {
            usage();
        }
    }
    if (!profile || request.output.empty() || request.schema.empty() || request.expected.empty())
    {
        usage();
    }
    return request;
}

Json receipt(const Request& request, const user::RankExport& result, const std::string& output_hash)
{
    Json report = {
        {"report_version", 1}, {"scope", "re3-rank-export"},
        {"operation", request.restore_digest ? "restore" : request.edit ? "set" : "preserve"},
        {"input_sha256", request.expected}, {"output_sha256", output_hash},
        {"schema_sha256", rank_pin().digest}, {"file_size", result.bytes.size()},
        {"changed_bytes", result.changed_bytes}
    };
    if (request.edit)
    {
        const auto& e = *request.edit;
        const int digits = e.kind == "Bool" ? 2 : 8;
        const auto from = hex(e.expected_bits, digits);
        const auto to = hex(e.replacement_bits, digits);
        report["change"] = {
            {"instance", e.instance}, {"ordinal", e.ordinal}, {"name", e.name},
            {"element", e.element ? Json(*e.element) : Json(nullptr)}, {"kind", e.kind},
            {"file_offset", *result.file_offset}, {"size", digits / 2},
            {"old_bits", from}, {"new_bits", to}
        };
        // Pass as individual arguments. No shell command or paths in the receipt.
        report["undo_args"] = Json::array({
            "--expect-sha256", output_hash, "--restore", request.expected,
            std::to_string(e.instance), std::to_string(e.ordinal),
            e.element ? std::to_string(*e.element) : "-", e.name, e.kind, to, from
        });
    }
    return report;
}
} // namespace

int handle_user_export(int argc, char* argv[])
{
    Request request;
    try
    {
        request = parse(argc, argv);
    }
    catch (const std::invalid_argument& error)
    {
        std::cerr << error.what() << '\n';
        return 2;
    }
    const auto source = read_file(request.input, Re3UserReader::max_file_bytes);
    if (sha256(source) != request.expected)
    {
        throw std::runtime_error("Input SHA-256 mismatch. Inspect the source again.");
    }
    const auto registry = load_pin(request.schema, rank_pin());
    const auto result = user::prepare_rank_export(source, registry, request.edit);
    const auto output_hash = sha256(result.bytes);
    if (request.restore_digest && output_hash != *request.restore_digest)
    {
        throw std::runtime_error("Restored bytes do not match the original SHA-256.");
    }
    const auto report = receipt(request, result, output_hash).dump(2);
    publish_verified(request.output, result.bytes, [&](const Path& staged) {
        const auto disk = read_file(staged, Re3UserReader::max_file_bytes);
        if (disk != result.bytes || sha256(disk) != output_hash ||
            user::prepare_rank_export(disk, registry).bytes != disk)
        {
            throw std::runtime_error("Staged output failed read-back verification.");
        }
        if (read_file(request.input, Re3UserReader::max_file_bytes) != source)
        {
            throw std::runtime_error("Source changed during export.");
        }
    });
    std::cout << report << '\n';
    return 0;
}
} // namespace reclone::cli
