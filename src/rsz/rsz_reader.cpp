
#include "reclone/rsz/rsz_reader.hpp"
#include "reclone/core/binary_reader.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace reclone::rsz
{

namespace
{

constexpr std::uint32_t RSZ_MAGIC = 0x005A5352;
constexpr std::size_t STANDARD_HEADER_SIZE = 48;
constexpr std::size_t OBJECT_RECORD_SIZE = 4;
constexpr std::size_t INSTANCE_RECORD_SIZE = 8;

RszReadResult failure(
    RszReadStatus status,
    std::string message
)
{
    RszReadResult result;

    result.status = status;
    result.error_message = std::move(message);

    return result;
}

bool section_fits(
    std::uint64_t offset,
    std::uint64_t count,
    std::uint64_t record_size,
    std::uint64_t limit
)
{
    if (offset > limit || record_size == 0)
    {
        return false;
    }

    return count <= (limit - offset) / record_size;
}

} // namespace

RszReadResult RszReader::read(
    std::span<const std::uint8_t> data,
    const RszReadOptions& options
) const
{
    if (data.empty())
    {
        return failure(
            RszReadStatus::InvalidInput,
            "RSZ input is empty."
        );
    }

    if (data.size() < 8)
    {
        return failure(
            RszReadStatus::TruncatedData,
            "RSZ signature or version is incomplete."
        );
    }

    try
    {
        core::BinaryReader reader(
            std::as_bytes(data),
            core::ByteOrder::LittleEndian
        );

        // Validate the RSZ signature.

        const auto magic = reader.read_u32();

        if (magic != RSZ_MAGIC)
        {
            return failure(
                RszReadStatus::InvalidHeader,
                "Invalid RSZ magic."
            );
        }

        const auto version = reader.read_u32();

        // Initially support the standard header family.
        // Legacy RE7 version 3 requires a separate parser.

        if (version != 8 && version != 16)
        {
            return failure(
                RszReadStatus::UnsupportedLayout,
                "Unsupported RSZ version: "
                    + std::to_string(version)
            );
        }

        if (
            options.layout_hint != RszHeaderLayout::Unknown &&
            options.layout_hint != RszHeaderLayout::Standard
        )
        {
            return failure(
                RszReadStatus::UnsupportedLayout,
                "RSZ version does not match the layout hint."
            );
        }

        if (data.size() < STANDARD_HEADER_SIZE)
        {
            return failure(
                RszReadStatus::TruncatedData,
                "Incomplete standard RSZ header."
            );
        }

        RszDocument document;

        auto& header = document.header;

        header.layout = RszHeaderLayout::Standard;
        header.version = version;
        header.header_size = STANDARD_HEADER_SIZE;

        // Counts are signed in the original binary layout.

        const auto object_count = reader.read_i32();
        const auto instance_count = reader.read_i32();
        const auto userdata_count = reader.read_i32();

        if (
            object_count < 0 ||
            instance_count < 0 ||
            userdata_count < 0
        )
        {
            return failure(
                RszReadStatus::InvalidHeader,
                "RSZ header contains a negative record count."
            );
        }

        header.object_count =
            static_cast<std::uint32_t>(object_count);

        header.instance_count =
            static_cast<std::uint32_t>(instance_count);

        header.userdata_count =
            static_cast<std::uint32_t>(userdata_count);

        if (header.object_count > options.max_table_records ||
            header.instance_count > options.max_table_records ||
            *header.userdata_count > options.max_table_records)
        {
            return failure(
                RszReadStatus::LimitExceeded,
                "RSZ table exceeds the configured record budget."
            );
        }

        // Preserve the reserved header field.

        header.flags = reader.read_u32();

        const auto instance_offset = reader.read_u64();
        const auto data_offset = reader.read_u64();
        const auto userdata_offset = reader.read_u64();

        header.object_table_offset = STANDARD_HEADER_SIZE;
        header.instance_info_offset = instance_offset;
        header.data_offset = data_offset;
        header.userdata_info_offset = userdata_offset;

        const std::uint64_t file_size = data.size();

        // Validate section offsets.

        if (
            instance_offset < STANDARD_HEADER_SIZE ||
            instance_offset > file_size ||
            data_offset < instance_offset ||
            data_offset > file_size
        )
        {
            return failure(
                RszReadStatus::InvalidSection,
                "Invalid RSZ instance or data offset."
            );
        }

        // A zero UserData offset is permitted only
        // when there are no UserData records.

        if (userdata_offset == 0 && userdata_count != 0)
        {
            return failure(
                RszReadStatus::InvalidSection,
                "Missing RSZ UserData section."
            );
        }

        if (
            userdata_offset != 0 &&
            (
                userdata_offset < instance_offset ||
                userdata_offset > data_offset
            )
        )
        {
            return failure(
                RszReadStatus::InvalidSection,
                "Invalid RSZ UserData offset."
            );
        }

        const auto instance_limit =
            userdata_offset != 0
                ? userdata_offset
                : data_offset;

        // Validate the complete object table before allocation.

        if (!section_fits(
                STANDARD_HEADER_SIZE,
                header.object_count,
                OBJECT_RECORD_SIZE,
                instance_offset
            ))
        {
            return failure(
                RszReadStatus::InvalidSection,
                "RSZ object table exceeds its section."
            );
        }

        // Validate the instance information table.

        if (!section_fits(
                instance_offset,
                header.instance_count,
                INSTANCE_RECORD_SIZE,
                instance_limit
            ))
        {
            return failure(
                RszReadStatus::InvalidSection,
                "RSZ instance table exceeds its section."
            );
        }

        // Version 8 uses embedded UserData records.
        // Version 16 uses external UserData references.
        // Validate record boundaries without decoding
        // their complete semantics yet.

        if (userdata_count > 0)
        {
            const std::uint64_t userdata_record_size =
                version == 8 ? 24 : 16;

            if (!section_fits(
                    userdata_offset,
                    static_cast<std::uint64_t>(userdata_count),
                    userdata_record_size,
                    data_offset
                ))
            {
                return failure(
                    RszReadStatus::InvalidSection,
                    "RSZ UserData table exceeds its section."
                );
            }
        }

        // Read the object table.

        reader.seek(STANDARD_HEADER_SIZE);

        document.object_table.reserve(
            header.object_count
        );

        for (
            std::uint32_t i = 0;
            i < header.object_count;
            ++i
        )
        {
            const auto instance_index = reader.read_u32();

            if (instance_index >= header.instance_count)
            {
                return failure(
                    RszReadStatus::InvalidSection,
                    "RSZ object references an invalid instance."
                );
            }

            document.object_table.push_back(
                instance_index
            );
        }

        // Read serialized instance information.

        reader.seek(
            static_cast<std::size_t>(instance_offset)
        );

        document.instances.reserve(
            header.instance_count
        );

        for (
            std::uint32_t i = 0;
            i < header.instance_count;
            ++i
        )
        {
            RszInstanceInfo instance;

            const auto record_start = reader.position();

            instance.type_id = reader.read_u32();
            instance.crc = reader.read_u32();

            if (options.preserve_unknown_data)
            {
                const auto record = data.subspan(
                    record_start,
                    INSTANCE_RECORD_SIZE
                );

                instance.raw_data.assign(
                    record.begin(),
                    record.end()
                );
            }

            document.instances.push_back(
                std::move(instance)
            );
        }

        // Preserve the serialized payload.
        // Field decoding will be implemented separately.

        const auto payload = data.subspan(
            static_cast<std::size_t>(data_offset)
        );

        document.data.assign(
            payload.begin(),
            payload.end()
        );

        // Preserve the complete original input, including
        // padding and sections not yet decoded.

        if (options.preserve_unknown_data)
        {
            document.raw_data.assign(
                data.begin(),
                data.end()
            );
        }

        RszReadResult result;

        result.status = RszReadStatus::Success;
        result.document = std::move(document);

        return result;
    }
    catch (const std::out_of_range& error)
    {
        return failure(
            RszReadStatus::TruncatedData,
            error.what()
        );
    }
    catch (const std::exception& error)
    {
        return failure(
            RszReadStatus::ParseError,
            error.what()
        );
    }
}

} // namespace reclone::rsz
