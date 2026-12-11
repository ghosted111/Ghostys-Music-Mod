// First-start tool download (worker thread only): URLDownloadToFileW, then
// Windows' own tar.exe (Windows 10 1803+) to unpack the one file we need.
#include "platform/tool_installer.hpp"
#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/win/win_util.hpp"

#include <urlmon.h>

#include <filesystem>

namespace gmm::platform {

bool download_file(const std::string& url, const std::string& dest_path)
{
    const std::string tmp = dest_path + ".download";
    remove_file(tmp);
    const HRESULT hr = URLDownloadToFileW(nullptr, win::widen(url).c_str(), win::widen(tmp).c_str(), 0, nullptr);
    if (FAILED(hr) || !file_exists(tmp)) {
        remove_file(tmp);
        return false;
    }
    remove_file(dest_path);
    if (!MoveFileExW(win::widen(tmp).c_str(), win::widen(dest_path).c_str(), MOVEFILE_REPLACE_EXISTING)) {
        remove_file(tmp);
        return false;
    }
    return true;
}

bool extract_zip_member(const std::string& zip_path, const std::string& member_name, const std::string& dest_dir)
{
    namespace fs = std::filesystem;
    wchar_t sysdir[MAX_PATH];
    const UINT n = GetSystemDirectoryW(sysdir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return false;
    const std::string tar = win::narrow(std::wstring(sysdir, n)) + "\\tar.exe";
    if (!file_exists(tar))
        return false;

    const std::string work = join(dest_dir, "_unpack");
    std::error_code ec;
    const auto find_and_move = [&]() -> bool {
        for (fs::recursive_directory_iterator it(fs::path(win::widen(work)), ec), end; !ec && it != end;
             it.increment(ec)) {
            if (it->is_regular_file(ec) && win::narrow(it->path().filename().wstring()) == member_name) {
                const fs::path target = fs::path(win::widen(dest_dir)) / it->path().filename();
                fs::remove(target, ec);
                fs::rename(it->path(), target, ec);
                return !ec;
            }
        }
        return false;
    };
    bool found = false;
    // First only the member we need (bsdtar wildcard), so the ffmpeg archive's
    // other programs are never written; then the whole archive as a fallback.
    for (const bool only_member : {true, false}) {
        fs::remove_all(fs::path(win::widen(work)), ec);
        ec.clear();
        create_dirs(work);
        ProcessSpec spec{tar, {"-xf", zip_path, "-C", work}, work};
        if (only_member)
            spec.args.push_back("*" + member_name);
        std::string out;
        if (run_capture(spec, 600000, out) == 0 && find_and_move()) {
            found = true;
            break;
        }
    }
    fs::remove_all(fs::path(win::widen(work)), ec);
    return found;
}

} // namespace gmm::platform
