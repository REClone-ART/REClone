#include "staged_output.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace
{
namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

void check(bool value, const char* message)
{
    if (!value)
    {
        throw std::runtime_error(message);
    }
}

Bytes read(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(file), {});
}

struct Sandbox
{
    fs::path dir = fs::current_path() / ("staging-" + std::to_string(std::random_device{}()));

    Sandbox() { check(fs::create_directory(dir), "Failed to isolate staging test"); }
    ~Sandbox()
    {
        std::error_code error;
        fs::remove_all(dir, error);
    }

    auto files() const
    {
        return std::distance(fs::directory_iterator(dir), fs::directory_iterator());
    }
};
} // namespace

int main()
try
{
    using reclone::cli::publish_verified;
    Sandbox sandbox;
    const auto out = sandbox.dir / "new file.user.2";
    const Bytes data{0, 0x0a, 0x1a, 0xff};
    const auto reject = [&](auto verify) {
        try
        {
            publish_verified(out, data, verify);
        }
        catch (const std::runtime_error&)
        {
            return;
        }
        throw std::runtime_error("Unexpected publication");
    };

    bool verified = false;
    reject([&](const auto& staged) {
        verified = read(staged) == data && !fs::exists(out);
        throw std::runtime_error("Forced verification failure");
    });
    check(verified && sandbox.files() == 0, "Verifier failure leaked output");
    reject([&](const auto&) {
        std::ofstream(out, std::ios::binary).put('X'); // another writer wins
    });
    check(sandbox.files() == 1 && read(out) == Bytes{'X'}, "Racing output overwritten");
    reject([](const auto&) {});
    check(sandbox.files() == 1 && read(out) == Bytes{'X'}, "Existing output overwritten");
    fs::remove(out);
    publish_verified(out, data, [&](const auto& staged) {
        check(read(staged) == data && !fs::exists(out), "Invalid staged bytes");
    });
    check(sandbox.files() == 1 && read(out) == data, "Published bytes or cleanup incorrect");
    return 0;
}
catch (const std::exception& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
