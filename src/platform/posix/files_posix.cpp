#include "platform/files.hpp"

#include <dlfcn.h>

#include <chrono>
#include <filesystem>

namespace gmm::platform {

namespace {
constexpr char kSep = '/';
std::filesystem::path to_path(const std::string& s) { return std::filesystem::path(s); }
std::string from_path(const std::filesystem::path& p) { return p.string(); }
} // namespace

std::FILE* open_file_utf8(const std::string& path, const char* mode)
{
    return std::fopen(path.c_str(), mode);
}

std::string module_directory()
{
    Dl_info info{};
    if (dladdr(reinterpret_cast<void*>(&module_directory), &info) && info.dli_fname) {
        std::error_code ec;
        const auto abs = std::filesystem::absolute(info.dli_fname, ec);
        return abs.parent_path().string();
    }
    return ".";
}

} // namespace gmm::platform

#include "platform/files_common.inc"
