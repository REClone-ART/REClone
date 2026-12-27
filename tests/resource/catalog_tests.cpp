#include "reclone/resource/catalog.hpp"
#include "reclone/resource/path.hpp"
#include "reclone/resource/format_versions.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace
{
using namespace reclone::resource;
namespace fs = std::filesystem;

void require(bool ok, const char* message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}

template<class Action>
void reject(Action action)
{
    try
    {
        action();
    }
    catch (const std::runtime_error&)
    {
        return;
    }
    throw std::runtime_error("Expected rejection.");
}

struct Fixture
{
    fs::path dir = fs::current_path() / ("resources-" + std::to_string(std::random_device{}()));

    Fixture() { require(fs::create_directory(dir), "Test directory creation failed."); }
    ~Fixture()
    {
        std::error_code error;
        fs::remove_all(dir, error);
    }
};

void formats()
{
    const auto rows = format_versions();
    require(rows.size() == 1592, "format evidence");
    std::pair<std::string_view, std::string_view> last;
    for (const auto& row : rows)
    {
        const auto key = std::pair{row.game, row.extension};
        require(key > last, "duplicate or out-of-order extension");
        last = key;
        require(find_format_version(row.game, row.extension) == &row, "raw version lookup");
        require(format_version(row.game, row.extension) == row.candidate(), "binary search");
    }
    require(format_version("re2", "tex") == 10 && format_version("re2rt", "tex") == 34 &&
            format_version("re3", "tex") == 190820018, "separate legacy and RT candidates");
    require(format_version("re9", "mesh") == 250925211, "global hint");
    require(!find_format_version("sf6", ".tex") && !find_format_version("unknown", "tex"),
            "unknown raw version");
    require(!format_version("dd2", "mesh") && !format_version("sf6", "lmap") &&
            !format_version("oniws", "mmtr") && !format_version("dd2", "eem"),
            "conflicting or nonpositive version");
    require(!format_version("", "tex") && !format_version("re2", ".tex") &&
            !format_version("re2-legacy", "tex"), "no fallback");
}

void paths()
{
    // Independent mmh3 vectors, UTF-16LE with seed 0xffffffff.
    require(path_hash("A.user.2") == 0x0aa13ab0e8117bccULL, "odd hash");
    require(path_hash("NATIVES\\STM//Sub/File.bin") == 0x25419873149e38baULL, "mixed case");
    require(path_hash("escape/character/enemy/em9300/animation/list/ em9300_motionlist.motlist.99")
            == 0x5235a90a5504feb8ULL, "significant space");
    require(re3_dependency_key("Sub/B.TEX") == "natives/stm/sub/b.tex.190820018", "version");
    require(re3_dependency_key("Sub/B.TEX.10") == "natives/stm/sub/b.tex.10", "explicit version");
    require(re3_dependency_key("motion/run.MOT") == "natives/stm/motion/run.mot.78", "motion");
    require(re3_dependency_key("A.efx") == "natives/stm/a.efx.2228526", "effect");
    require(re3_dependency_key("a.MOT.79") == "natives/stm/a.mot.79", "other version");
    require(re3_dependency_key("a.msg.stm") == "natives/stm/a.msg.stm", "no locale rewriting");
    require(re3_dependency_key("a.other") == "natives/stm/a.other", "unknown extension");
    require(re3_suffix("v1.0/x.MOTLIST.99") == "motlist.99", "known physical suffix");
    require(re3_suffix("intro.MOV.1.STM") == "mov.1.stm", "explicit platform");
    require(re3_suffix("a.bnk.2.stm.EN") == "bnk.2.stm.en", "explicit language");
    require(re3_suffix("a.bnk.2.en").empty() && re3_suffix("a.bnk.2.stm.xx").empty() &&
            re3_suffix("a.user.2.stm").empty() && re3_suffix("a.pck.4.stm.de").empty(),
            "unsupported platform, language or version");
    require(re3_dependency_key("a.bnk.2.stm.de") == "natives/stm/a.bnk.2.stm.de",
            "preserve explicit platform and language");
    require(re3_suffix("a.mot.79").empty() && re3_suffix("a.mot").empty() &&
            re3_suffix("a.unknown.3").empty() && re3_suffix("a").empty(), "no suffix guess");
    for (auto path : {"", "/", "//server/file", "D:\\path", "../a", "a/..", "./x", "a/./b",
                      "a/../b", "a/", "natives/x64/a", "b:alt", "a/.. /b", "a\x01", "x\xff"})
    {
        try
        {
            (void)normalize_path(path);
        }
        catch (const std::invalid_argument&)
        {
            continue;
        }
        throw std::runtime_error("Invalid resource name accepted.");
    }
}

void session()
{
    Fixture temp;
    const auto stm = temp.dir / "stm";
    fs::create_directories(stm / "sub");
    std::ofstream(stm / "a") << "ab";
    std::ofstream(stm / "sub" / "b") << "cd";
    std::ofstream(temp.dir / "names.txt") << "A\na\nabsent\n";
    std::stop_source stop;
    Options options;
    options.stop = stop.get_token();
    options.names = temp.dir / "names.txt";
    options.cache_bytes = 2;
    const Mount mount{Source::Stm, stm};
    Catalog catalog({mount}, options);
    require(catalog.duplicate_names() == 1 && catalog.unmatched_names() == 1, "list diagnostics");
    require(catalog.entries().size() == 2 && catalog.resolve("a").selected == 0 &&
            catalog.resolve("sub/b").selected == 1, "stable order");
    require(catalog.contains_output(stm / "sub" / "new") &&
            !catalog.contains_output(temp.dir / "out"), "mount protection");
    const auto a = catalog.read(0);
    require(*a == Bytes{'a', 'b'} && a == catalog.read(0), "cache hit");
    require(*catalog.read(1) == Bytes{'c', 'd'}, "read subdirectory");
    require(a != catalog.read(0) && a->size() == 2, "eviction and retained owner");
    std::ofstream(stm / "a") << "changed";
    reject([&] { (void)catalog.read(0); });
    stop.request_stop();
    reject([&] { (void)catalog.read(1); });
    reject([&] { (void)catalog.resolve("a"); });
    reject([&] { Catalog cancelled({mount}, options); });

    options.stop = {};
    options.max_bytes = 1;
    Catalog bounded({mount}, options);
    reject([&] { (void)bounded.read(1); });
}
} // namespace

int main()
try
{
    formats();
    paths();
    session();
    return 0;
}
catch (const std::exception& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
