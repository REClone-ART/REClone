#include "asset_io.hpp"
#include "reclone/resource/cfil.hpp"

#include <nlohmann/json.hpp>
#include <iostream>

namespace reclone::cli
{
namespace
{
using namespace resource;
unsigned version(std::string_view name)
{
    if (name.ends_with(".cfil.3")) return 3;
    if (name.ends_with(".cfil.7")) return 7;
    throw std::runtime_error("CFIL requires the .cfil.3 or .cfil.7 suffix.");
}

std::uint8_t byte_id(std::string_view s)
{
    const auto value = asset_index(s);
    if (value > 255) throw std::runtime_error("Layer or mask ID exceeds one byte.");
    return static_cast<std::uint8_t>(value);
}

constexpr unsigned order[]{3,2,1,0,5,4,7,6,8,9,10,11,12,13,14,15};

CfilGuid guid(std::string_view text)
{
    if (text.size() != 36) throw std::runtime_error("Expected a GUID.");
    CfilGuid out{};
    unsigned at = 0;
    for (unsigned i = 0; i < 16; ++i)
    {
        if ((i==4 || i==6 || i==8 || i==10) && text[at++] != '-')
            throw std::runtime_error("Invalid GUID separator.");
        unsigned n{};
        auto p = text.data() + at;
        auto r = std::from_chars(p,p+2,n,16);
        if (r.ec != std::errc{} || r.ptr != p+2) throw std::runtime_error("Invalid GUID digit.");
        out[order[i]] = static_cast<std::byte>(n);
        at += 2;
    }
    return out;
}

std::string show(const CfilGuid& id)
{
    constexpr auto hex = "0123456789abcdef";
    std::string text;
    for (unsigned i = 0; i < 16; ++i)
    {
        if (i==4 || i==6 || i==8 || i==10) text += '-';
        const auto n = std::to_integer<unsigned>(id[order[i]]);
        text += hex[n>>4];
        text += hex[n&15];
    }
    return text;
}

Cfil create(unsigned v, int argc, char* argv[])
{
    if (v == 3)
    {
        CfilIndices d;
        d.layer = byte_id(argv[4]);
        for (int i = 5; i < argc; ++i) d.masks.push_back(byte_id(argv[i]));
        return d;
    }
    CfilGuids d;
    d.layer = guid(argv[4]);
    for (int i = 5; i < argc; ++i) d.masks.push_back(guid(argv[i]));
    return d;
}

void edit(Cfil& doc, std::string_view field, std::string_view value)
{
    if (auto* indices = std::get_if<CfilIndices>(&doc))
    {
        if (field == "layer") indices->layer = byte_id(value);
        else if (field.starts_with("mask:")) indices->masks.at(asset_index(field.substr(5))) = byte_id(value);
        else throw std::runtime_error("Unsupported CFIL index field.");
        return;
    }
    auto& d = std::get<CfilGuids>(doc);
    if (field == "layer") d.layer = guid(value);
    else if (field.starts_with("mask:")) d.masks.at(asset_index(field.substr(5))) = guid(value);
    else if (field.starts_with("attribute:")) d.attributes.at(asset_index(field.substr(10))) = guid(value);
    else throw std::runtime_error("Unsupported CFIL GUID field.");
}
} // namespace

int handle_cfil(int argc, char* argv[])
{
    const std::string_view action = argc > 2 ? argv[2] : "";
    const bool fresh = action == "create" && argc >= 5;
    const bool edit_field = action == "edit" && argc == 7;
    if (!fresh && !edit_field && !(action == "inspect" && argc == 4) && !(action == "copy" && argc == 5))
        throw std::runtime_error("Use cfil inspect FILE, create OUT LAYER [MASK ...], "
                                 "edit FILE FIELD VALUE OUT or copy FILE OUT.");
    const auto v = version(argv[3]);
    resource::Cfil doc;
    if (fresh) doc = create(v, argc, argv);
    else
    {
        const auto raw = user_io::read_file(argv[3], 2u << 20);
        const auto bytes = std::as_bytes(std::span(raw));
        doc = resource::read_cfil(bytes, v);
        if (!std::ranges::equal(resource::write_cfil(doc), bytes))
            throw std::runtime_error("CFIL round trip differs.");
        if (edit_field) edit(doc, argv[4], argv[5]);
    }
    nlohmann::json result{{"version",v}};
    if (const auto* indices = std::get_if<resource::CfilIndices>(&doc))
    {
        result["layer"] = indices->layer;
        result["masks"] = indices->masks;
    }
    else
    {
        const auto& d = std::get<resource::CfilGuids>(doc);
        result["layer"] = show(d.layer);
        result["material_raw"] = show(d.material_raw);
        result["status_raw"] = d.status_raw;
        result["masks"] = nlohmann::json::array();
        result["attributes"] = nlohmann::json::array();
        for (const auto& m : d.masks) result["masks"].push_back(show(m));
        for (const auto& a : d.attributes) result["attributes"].push_back(show(a));
    }
    if (action != "inspect")
    {
        const char* dest = argv[fresh ? 3 : argc-1];
        if (version(dest) != v) throw std::runtime_error("CFIL output version mismatch.");
        const auto encoded = resource::write_cfil(doc);
        publish_asset(dest, encoded, [&](auto bytes) {
            if (resource::write_cfil(resource::read_cfil(bytes,v)) != encoded)
                throw std::runtime_error("CFIL reopen mismatch.");
        });
        result["reopened"] = true;
    }
    std::cout << result.dump(2) << '\n';
    return 0;
}
} // namespace reclone::cli
