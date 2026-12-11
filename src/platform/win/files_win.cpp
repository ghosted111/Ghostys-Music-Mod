#include "platform/files.hpp"
#include "platform/win/win_util.hpp"

#include <chrono>
#include <filesystem>

namespace gmm::platform {

namespace {
constexpr char kSep = '\\';
std::filesystem::path to_path(const std::string& s) { return std::filesystem::path(win::widen(s)); }
std::string from_path(const std::filesystem::path& p) { return win::narrow(p.wstring()); }
} // namespace

std::FILE* open_file_utf8(const std::string& path, const char* mode)
{
    std::FILE* f = nullptr;
    const std::wstring wmode = win::widen(mode);
    if (_wfopen_s(&f, win::widen(path).c_str(), wmode.c_str()) != 0)
        return nullptr;
    return f;
}

std::string module_directory()
{
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&module_directory), &self))
        return ".";
    std::wstring buf(MAX_PATH, L'\0');
    while (true) {
        const DWORD n = GetModuleFileNameW(self, buf.data(), static_cast<DWORD>(buf.size()));
        if (n == 0)
            return ".";
        if (n < buf.size()) {
            buf.resize(n);
            break;
        }
        buf.resize(buf.size() * 2);
    }
    const auto pos = buf.find_last_of(L"\\/");
    return win::narrow(pos == std::wstring::npos ? buf : buf.substr(0, pos));
}

} // namespace gmm::platform

#include "platform/files_common.inc"
