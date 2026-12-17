#include "reclone/rsz/rsz_reader.hpp"
#include "reclone/rsz/rsz_writer.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
using namespace reclone::rsz;

void check(bool ok, const char* message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}

void reject(const RszDocument& doc, RszWriteOptions options = {})
{
    const auto result = RszWriter{}.write(doc, options);
    check(!result.succeeded() && !result.data && !result.error_message.empty(),
          "Preservation accepted a changed document or returned partial bytes");
}

void exercise(std::uint8_t table)
{
    // One root, a null record, two table positions, a nonzero reserved
    // word, noncanonical gap bytes and an uninterpreted payload.
    std::vector<std::uint8_t> bytes(85);
    bytes[0] = 'R';
    bytes[1] = 'S';
    bytes[2] = 'Z';
    bytes[4] = 16;
    bytes[8] = 1;
    bytes[12] = 2;
    bytes[20] = 0xff;
    bytes[24] = table;
    bytes[32] = 80;
    bytes[40] = 80;
    bytes[48] = 1;
    bytes[table + 8] = 23;
    bytes[table + 12] = 91;
    bytes[77] = 0xa5;
    bytes[84] = 0xef;
    const auto input = RszReader{}.read(bytes);
    check(input.succeeded(), "Bad control");
    const auto& doc = *input.document;
    auto saved = RszWriter{}.write(doc);
    check(saved.succeeded() && *saved.data == bytes, "Preservation changed bytes");
    check(RszReader{}.read(*saved.data).document == input.document, "Reopen failed");
    saved.data->front() = 0;
    check(doc.raw_data == bytes, "Output aliases input");

    reject(doc, {RszHeaderLayout::Re7NonRt, true});
    reject(doc, {RszHeaderLayout::Standard, false});
    auto change = [&](auto mutate) {
        auto copy = doc;
        mutate(copy);
        reject(copy);
    };
    change([](auto& d) { d.header.flags = 0; });
    change([](auto& d) { d.header.data_offset = 81; });
    change([](auto& d) { d.object_table[0] = 0; });
    change([](auto& d) { d.instances[1].type_id = 7; });
    change([](auto& d) { d.instances[1].userdata_index = 0; });
    change([](auto& d) { d.instances[1].raw_data.clear(); });
    change([](auto& d) { d.data.back() = 0; });
    change([](auto& d) { d.raw_data[0] = 0; });
    change([](auto& d) { d.raw_data.clear(); });
    bytes[4] = 8;
    const auto other = RszReader{}.read(bytes);
    check(other.succeeded(), "Bad v8 control");
    reject(*other.document);
}
} // namespace

int main()
try
{
    exercise(52);
    exercise(56);
    return 0;
}
catch (const std::exception& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
