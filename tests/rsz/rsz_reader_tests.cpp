
#include "reclone/rsz/rsz_reader.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <vector>

using namespace reclone::rsz;

namespace
{

int failures = 0;

void check(bool condition, const std::string& message)
{
    if (!condition)
    {
        std::cerr << "[FAIL] " << message << '\n';
        ++failures;
    }
    else
    {
        std::cout << "[PASS] " << message << '\n';
    }
}

// Write little-endian fixture values independently
// of the REClone BinaryReader implementation.

void write_u32(
    std::vector<std::uint8_t>& data,
    std::size_t offset,
    std::uint32_t value
)
{
    for (std::size_t i = 0; i < 4; ++i)
    {
        data.at(offset + i) =
            static_cast<std::uint8_t>(
                (value >> (i * 8)) & 0xFF
            );
    }
}

void write_u64(
    std::vector<std::uint8_t>& data,
    std::size_t offset,
    std::uint64_t value
)
{
    for (std::size_t i = 0; i < 8; ++i)
    {
        data.at(offset + i) =
            static_cast<std::uint8_t>(
                (value >> (i * 8)) & 0xFF
            );
    }
}

// Construct a synthetic standard RSZ document.
//
// 0x00 - Header (48 bytes)
// 0x30 - Object table
// 0x38 - Instance information
// 0x50 - Serialized payload

std::vector<std::uint8_t> make_fixture(
    std::uint32_t version = 16
)
{
    std::vector<std::uint8_t> data(84, 0);

    // RSZ header
    write_u32(data, 0x00, 0x005A5352);
    write_u32(data, 0x04, version);
    write_u32(data, 0x08, 1);
    write_u32(data, 0x0C, 2);
    write_u32(data, 0x10, 0);
    write_u32(data, 0x14, 0);

    write_u64(data, 0x18, 0x38);
    write_u64(data, 0x20, 0x50);
    write_u64(data, 0x28, 0x50);

    // Object table references instance 1.
    write_u32(data, 0x30, 1);

    // Instance 0: null instance.
    write_u32(data, 0x38, 0);
    write_u32(data, 0x3C, 0);

    // Instance 1: synthetic type ID and CRC.
    write_u32(data, 0x40, 0x12345678);
    write_u32(data, 0x44, 0xABCDEF01);

    // Opaque serialized payload.
    data[0x50] = 0x11;
    data[0x51] = 0x22;
    data[0x52] = 0x33;
    data[0x53] = 0x44;

    return data;
}

void expect_failure(
    const std::vector<std::uint8_t>& data,
    RszReadStatus expected,
    const std::string& message
)
{
    const RszReader reader;
    const auto result = reader.read(data);

    check(
        result.status == expected &&
        !result.succeeded() &&
        !result.document.has_value() &&
        !result.error_message.empty(),
        message
    );
}

void test_valid_document(std::uint32_t version)
{
    const auto data = make_fixture(version);

    const RszReader reader;
    const auto result = reader.read(data);

    check(
        result.succeeded(),
        "Read valid RSZ version " +
            std::to_string(version)
    );

    if (!result.succeeded())
    {
        std::cerr << result.error_message << '\n';
        return;
    }

    const auto& document = *result.document;
    const auto& header = document.header;

    check(
        header.layout == RszHeaderLayout::Standard,
        "Detect standard RSZ layout"
    );

    check(header.version == version, "Read RSZ version");
    check(header.header_size == 48, "Read header size");
    check(header.object_count == 1, "Read object count");
    check(header.instance_count == 2, "Read instance count");
    check(header.userdata_count == 0, "Read UserData count");

    check(
        header.object_table_offset == 0x30,
        "Read object table offset"
    );

    check(
        header.instance_info_offset == 0x38,
        "Read instance information offset"
    );

    check(
        header.data_offset == 0x50,
        "Read serialized data offset"
    );

    check(
        header.userdata_info_offset == 0x50,
        "Read UserData offset"
    );

    check(
        document.object_table ==
            std::vector<std::uint32_t>{1},
        "Preserve object table"
    );

    check(
        document.instances.size() == 2,
        "Decode instance information records"
    );

    if (document.instances.size() == 2)
    {
        check(
            document.instances[0].type_id == 0,
            "Preserve null instance type ID"
        );

        check(
            document.instances[0].crc == 0,
            "Preserve null instance CRC"
        );

        check(
            document.instances[1].type_id == 0x12345678,
            "Read serialized type identifier"
        );

        check(
            document.instances[1].crc == 0xABCDEF01,
            "Read instance CRC"
        );

        check(
            document.instances[1].raw_data.size() == 8,
            "Preserve raw instance information"
        );
    }

    check(
        document.data ==
            std::vector<std::uint8_t>{
                0x11, 0x22, 0x33, 0x44
            },
        "Preserve serialized payload"
    );

    check(
        document.raw_data == data,
        "Preserve complete original binary"
    );
}

void test_invalid_input()
{
    expect_failure(
        {},
        RszReadStatus::InvalidInput,
        "Reject empty input"
    );

    expect_failure(
        {0x52, 0x53, 0x5A},
        RszReadStatus::TruncatedData,
        "Reject truncated signature"
    );

    auto data = make_fixture();

    data.resize(32);

    expect_failure(
        data,
        RszReadStatus::TruncatedData,
        "Reject truncated standard header"
    );
}

void test_invalid_magic()
{
    auto data = make_fixture();

    write_u32(data, 0x00, 0xDEADBEEF);

    expect_failure(
        data,
        RszReadStatus::InvalidHeader,
        "Reject invalid RSZ magic"
    );
}

void test_unsupported_version()
{
    expect_failure(
        make_fixture(3),
        RszReadStatus::UnsupportedLayout,
        "Reject unsupported legacy RE7 layout"
    );

    expect_failure(
        make_fixture(999),
        RszReadStatus::UnsupportedLayout,
        "Reject unknown RSZ version"
    );
}

void test_invalid_counts()
{
    auto data = make_fixture();

    write_u32(data, 0x08, 0xFFFFFFFF);

    expect_failure(
        data,
        RszReadStatus::InvalidHeader,
        "Reject negative object count"
    );

    data = make_fixture();
    write_u32(data, 0x0C, 0xFFFFFFFF);

    expect_failure(
        data,
        RszReadStatus::InvalidHeader,
        "Reject negative instance count"
    );

    data = make_fixture();
    write_u32(data, 0x10, 0xFFFFFFFF);

    expect_failure(
        data,
        RszReadStatus::InvalidHeader,
        "Reject negative UserData count"
    );

    data = make_fixture();
    write_u32(data, 0x08, 0x7FFFFFFF);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject oversized object table"
    );

    data = make_fixture();
    write_u32(data, 0x0C, 0x7FFFFFFF);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject oversized instance table"
    );
}

void test_invalid_offsets()
{
    auto data = make_fixture();

    write_u64(data, 0x18, 0x10);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject instance offset inside header"
    );

    data = make_fixture();
    write_u64(data, 0x20, 0x30);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject invalid section ordering"
    );

    data = make_fixture();
    write_u64(data, 0x20, 1000);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject data offset beyond input"
    );

    data = make_fixture();

    write_u64(
        data,
        0x18,
        std::numeric_limits<std::uint64_t>::max()
    );

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject excessive 64-bit offset"
    );

    data = make_fixture();
    write_u64(data, 0x18, 0x32);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject overlapping object table"
    );
}

void test_invalid_reference()
{
    auto data = make_fixture();

    // Only instance indices 0 and 1 exist.
    write_u32(data, 0x30, 2);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject invalid instance reference"
    );
}

void test_userdata_boundaries()
{
    auto data = make_fixture();

    write_u32(data, 0x10, 1);
    write_u64(data, 0x28, 0);

    expect_failure(
        data,
        RszReadStatus::InvalidSection,
        "Reject missing UserData section"
    );

    for (const std::uint32_t version : {8u, 16u})
    {
        data = make_fixture(version);

        write_u32(data, 0x10, 1);

        expect_failure(
            data,
            RszReadStatus::InvalidSection,
            "Reject truncated UserData table in version " +
                std::to_string(version)
        );
    }
}

// A one-root document can put the first entry immediately after
// the root index. Never round a declared table offset up to 8 bytes.
void test_declared_table_offset()
{
    auto data = make_fixture();
    write_u64(data, 0x18, 0x34);
    write_u32(data, 0x3c, 0x12345678);
    write_u32(data, 0x40, 0xabcdef01);
    write_u32(data, 0x44, 0xa5a5a5a5); // nonzero gap

    const auto result = RszReader{}.read(data);
    check(
        result.succeeded() &&
        result.document->instances.size() == 2 &&
        result.document->instances[1].type_id == 0x12345678 &&
        result.document->instances[1].crc == 0xabcdef01 &&
        result.document->raw_data == data,
        "Honor RSZ+0x34 and preserve nonzero gap bytes"
    );
}

void test_structural_limits()
{
    for (const auto version : {8u, 16u})
    {
        auto data = make_fixture(version);
        const auto row_size = version == 8 ? 24u : 16u;
        write_u32(data, 0x10, 1);
        write_u64(data, 0x28, 0x48);
        write_u64(data, 0x20, 0x48 + row_size);
        data.resize(0x48 + row_size, 0xa5);

        // These are opaque bytes. The structural API checks only
        // table capacity and can accept an empty field stream.
        const auto result = RszReader{}.read(data);
        check(
            result.succeeded() && result.document->raw_data == data &&
            result.document->data.empty(),
            "Accept exact UserData extent with no payload, v" +
                std::to_string(version)
        );

        write_u64(data, 0x20, data.size() - 1);
        expect_failure(
            data, RszReadStatus::InvalidSection,
            "Reject one-byte UserData overlap, v" + std::to_string(version)
        );

        data = make_fixture(version);
        bool rejected = true;
        for (std::size_t n = 0; n < 0x50; ++n)
        {
            const auto prefix = RszReader{}.read(
                std::span<const std::uint8_t>(data).first(n)
            );
            rejected &= !prefix.succeeded() && !prefix.document.has_value();
        }
        check(rejected, "Reject all prefixes before declared payload start");
    }
}

void test_layout_hint()
{
    const auto data = make_fixture();

    const RszReader reader;
    RszReadOptions options;

    options.layout_hint = RszHeaderLayout::Standard;

    check(
        reader.read(data, options).succeeded(),
        "Accept matching layout hint"
    );

    options.layout_hint = RszHeaderLayout::Re7NonRt;

    const auto result = reader.read(data, options);

    check(
        result.status == RszReadStatus::UnsupportedLayout &&
        !result.document.has_value(),
        "Reject incompatible layout hint"
    );
}

void test_preservation_option()
{
    const auto data = make_fixture();

    const RszReader reader;
    RszReadOptions options;

    options.preserve_unknown_data = false;

    const auto result = reader.read(data, options);

    check(
        result.succeeded(),
        "Read with raw preservation disabled"
    );

    if (!result.succeeded())
    {
        return;
    }

    const auto& document = *result.document;

    check(
        document.raw_data.empty(),
        "Do not retain complete raw input"
    );

    bool instance_raw_empty = true;

    for (const auto& instance : document.instances)
    {
        if (!instance.raw_data.empty())
        {
            instance_raw_empty = false;
        }
    }

    check(
        instance_raw_empty,
        "Do not retain raw instance records"
    );

    check(
        document.data ==
            std::vector<std::uint8_t>{
                0x11, 0x22, 0x33, 0x44
            },
        "Retain serialized payload when raw preservation is disabled"
    );
}

} // namespace

int main()
{
    std::cout << "REClone RSZ Reader Tests\n\n";

    test_valid_document(8);
    test_valid_document(16);

    test_invalid_input();
    test_invalid_magic();
    test_unsupported_version();
    test_invalid_counts();
    test_invalid_offsets();
    test_invalid_reference();
    test_userdata_boundaries();
    test_declared_table_offset();
    test_structural_limits();
    test_layout_hint();
    test_preservation_option();

    std::cout << '\n';

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All RSZ reader tests passed.\n";

    return 0;
}
