#include "staged_output.hpp"

#include <cstdio>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>

namespace reclone::cli
{
namespace fs = std::filesystem;

namespace
{
struct Cleanup
{
    const fs::path& path;
    ~Cleanup()
    {
        std::error_code error;
        fs::remove(path, error);
        if (error)
        {
            std::cerr << "Warning: unable to remove staging file " << path << '\n';
        }
    }
};
} // namespace

void publish_verified(const fs::path& destination, std::span<const std::uint8_t> bytes,
                      const std::function<void(const fs::path&)>& verify)
{
    if (!destination.has_filename() || fs::exists(fs::symlink_status(destination)))
    {
        throw std::runtime_error("Output must be a new file. Existing paths are protected.");
    }
    std::random_device random;
    const auto temp = destination.parent_path() /
        (".reclone-" + std::to_string(random()) + "-" + std::to_string(random()) + ".tmp");
    // Exclusive creation. Never open the requested destination for writing.
    if (temp == destination)
    {
        throw std::runtime_error("Output conflicts with staging name.");
    }
#ifdef _WIN32
    std::FILE* file = nullptr;
    if (_wfopen_s(&file, temp.c_str(), L"wbx") != 0)
#else
    std::FILE* file = std::fopen(temp.c_str(), "wbx");
    if (!file)
#endif
    {
        throw std::runtime_error("Cannot create staging file in the output directory.");
    }
    const Cleanup cleanup{temp};
    const auto written = bytes.empty() ? 0 : std::fwrite(bytes.data(), 1, bytes.size(), file);
    if (std::fclose(file) != 0 || written != bytes.size())
    {
        throw std::runtime_error("Failed to finish staging the entire resource.");
    }
    verify(temp);

    // Creating a link fails atomically if another writer won the destination.
    // Replacing rename or a truncating copy would lose that protection.
    std::error_code error;
    fs::create_hard_link(temp, destination, error);
    if (error)
    {
        throw std::runtime_error("Cannot publish a new output via hard link: " + error.message());
    }
}
} // namespace reclone::cli
