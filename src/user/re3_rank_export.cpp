#include "reclone/user/re3_rank_export.hpp"

#include "reclone/rsz/rsz_writer.hpp"
#include "reclone/core/binary_writer.hpp"
#include "reclone/user/re3_rank_fields.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace reclone::user
{
namespace
{
using Bytes = std::span<const std::uint8_t>;

Re3UserDocument parse(Bytes bytes)
{
    auto result = Re3UserReader{}.read(bytes);
    if (!result.succeeded())
    {
        throw std::runtime_error(result.error_message);
    }
    return std::move(*result.document);
}

std::vector<std::uint8_t> preserve(const Re3UserDocument& doc, Bytes source)
{
    auto inner = rsz::RszWriter{}.write(doc.rsz);
    if (!inner.succeeded())
    {
        throw std::runtime_error(inner.error_message);
    }
    std::vector<std::uint8_t> bytes;
    bytes.reserve(source.size());
    bytes.insert(bytes.end(), doc.prefix.begin(), doc.prefix.end());
    bytes.insert(bytes.end(), inner.data->begin(), inner.data->end());
    if (!std::ranges::equal(bytes, source))
    {
        throw std::runtime_error("Unchanged USER export failed byte comparison.");
    }
    return bytes;
}

const RankObservation& select(const RankTrace& trace, const RankEdit& edit)
{
    const auto row = std::ranges::find_if(trace.rows, [&](const auto& r) {
        return r.instance == edit.instance && r.ordinal == edit.ordinal &&
               r.element == edit.element;
    });
    if (row == trace.rows.end() || row->name != edit.name || row->kind != edit.kind ||
        row->bits != edit.expected_bits)
    {
        throw std::runtime_error("Rank selector, field identity or expected bits mismatch.");
    }
    if (row->kind == "Bool")
    {
        if (edit.replacement_bits > 1)
        {
            throw std::runtime_error("Expected a canonical Bool.");
        }
    }
    else if (row->kind == "F32")
    {
        if (!std::isfinite(std::bit_cast<float>(row->bits)) ||
            !std::isfinite(std::bit_cast<float>(edit.replacement_bits)))
        {
            throw std::runtime_error("Only finite F32 edits are supported.");
        }
    }
    else if (row->kind != "S32")
    {
        throw std::runtime_error("Counts and object references cannot be edited.");
    }
    if (row->bits == edit.replacement_bits)
    {
        throw std::runtime_error("Edit leaves the scalar unchanged. Use an unchanged export.");
    }
    return *row;
}

auto identity(const RankObservation& r)
{
    return std::tie(r.instance, r.ordinal, r.element, r.name, r.kind, r.target_type,
                    r.payload_offset, r.gap_before, r.size, r.alignment);
}

void verify_trace(const RankTrace& before, const RankTrace& after,
                  const std::optional<RankEdit>& edit, std::optional<std::size_t> offset)
{
    if (before.rows.size() != after.rows.size())
    {
        throw std::runtime_error("Rank trace length changed on reopen.");
    }
    for (std::size_t i = 0; i < before.rows.size(); ++i)
    {
        const auto& a = before.rows[i];
        const auto& b = after.rows[i];
        // Compare bits, including signed zero and any untouched NaN payload.
        const auto expected = edit && a.payload_offset == offset ? edit->replacement_bits : a.bits;
        if (identity(a) != identity(b) || b.bits != expected)
        {
            throw std::runtime_error("Unexpected rank observation on reopen.");
        }
    }
}

void replace_scalar(std::vector<std::uint8_t>& bytes, std::size_t start,
                    std::size_t width, const RankEdit& edit)
{
    if (start > bytes.size() || width > bytes.size() - start || (width != 1 && width != 4))
    {
        throw std::runtime_error("Invalid rank scalar span.");
    }
    auto span = std::as_writable_bytes(std::span(bytes)).subspan(start, width);
    core::BinaryReader reader(span);
    const auto old = width == 1 ? reader.read_u8() : reader.read_u32();
    if (old != edit.expected_bits)
    {
        throw std::runtime_error("Original scalar bytes mismatch.");
    }
    core::BinaryWriter writer(span);
    if (width == 1)
    {
        writer.write_u8(static_cast<std::uint8_t>(edit.replacement_bits));
    }
    else
    {
        writer.write_u32(edit.replacement_bits);
    }
}
} // namespace

RankExport prepare_rank_export(
    Bytes source, const rsz::schema::SchemaRegistry& registry, const std::optional<RankEdit>& edit)
{
    const auto doc = parse(source);
    const auto before = observe_rank_fields(doc, registry);
    RankExport result;
    result.bytes = preserve(doc, source);
    std::optional<std::size_t> payload_offset;
    if (edit)
    {
        const auto& row = select(before, *edit);
        payload_offset = row.payload_offset;
        const auto start = doc.rsz_offset() + *doc.rsz.header.data_offset + row.payload_offset;
        if (start > source.size() || row.size > source.size() - start)
        {
            throw std::runtime_error("Scalar outside the original resource.");
        }
        result.file_offset = static_cast<std::size_t>(start);
        replace_scalar(result.bytes, *result.file_offset, row.size, *edit);
        for (std::size_t i = 0; i < row.size; ++i)
        {
            result.changed_bytes += result.bytes[start + i] != source[start + i];
        }
    }

    const auto reopened = parse(result.bytes);
    const auto after = observe_rank_fields(reopened, registry);
    verify_trace(before, after, edit, payload_offset);
    if (edit)
    {
        // Resolve the inverse against the reopened layout. Restoring those
        // bytes must reproduce the entire input, including every opaque gap.
        auto inverse = *edit;
        std::swap(inverse.expected_bits, inverse.replacement_bits);
        const auto& row = select(after, inverse);
        const auto start = reopened.rsz_offset() + *reopened.rsz.header.data_offset +
                           row.payload_offset;
        if (start != result.file_offset || !result.changed_bytes)
        {
            throw std::runtime_error("Rank edit failed span verification.");
        }
        auto restored = result.bytes;
        replace_scalar(restored, *result.file_offset, row.size, inverse);
        if (!std::ranges::equal(restored, source))
        {
            throw std::runtime_error("Inverse edit failed whole-file comparison.");
        }
    }
    return result;
}
} // namespace reclone::user
