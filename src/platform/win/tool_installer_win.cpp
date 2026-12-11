// First-start tool download (worker thread only): Windows' own curl.exe (or
// URLDownloadToFileW as a fallback), then Windows' own tar.exe (Windows 10
// 1803+) to unpack the one file we need. Both can be cancelled at any time.
#include "platform/tool_installer.hpp"
#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/win/win_util.hpp"

#include <urlmon.h>

#include <filesystem>

namespace gmm::platform {

namespace {

std::string system32_exe(const char* name)
{
    wchar_t sysdir[MAX_PATH];
    const UINT n = GetSystemDirectoryW(sysdir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return {};
    const std::string p = win::narrow(std::wstring(sysdir, n)) + "\\" + name;
    return file_exists(p) ? p : std::string();
}

// Lets URLDownloadToFileW be abandoned: returning E_ABORT from OnProgress stops it.
class AbortableBinding final : public IBindStatusCallback {
public:
    explicit AbortableBinding(const std::atomic<bool>* cancel) : cancel_(cancel) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override
    {
        if (riid == IID_IUnknown || riid == IID_IBindStatusCallback) {
            *out = static_cast<IBindStatusCallback*>(this);
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }    // lives on the caller's stack
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE OnStartBinding(DWORD, IBinding*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPriority(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE OnLowResource(DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnProgress(ULONG, ULONG, ULONG, LPCWSTR) override
    {
        return cancel_ && cancel_->load() ? E_ABORT : S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnStopBinding(HRESULT, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetBindInfo(DWORD*, BINDINFO*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDataAvailable(DWORD, DWORD, FORMATETC*, STGMEDIUM*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnObjectAvailable(REFIID, IUnknown*) override { return S_OK; }

private:
    const std::atomic<bool>* cancel_;
};

bool cancelled(const std::atomic<bool>* cancel)
{
    return cancel && cancel->load();
}

} // namespace

bool download_file(const std::string& url, const std::string& dest_path, const std::atomic<bool>* cancel)
{
    const std::string tmp = dest_path + ".download";
    remove_file(tmp);
    bool ok = false;
    // curl.exe ships with Windows 10 1803+. As a child process it can be killed
    // at once on shutdown, and it gives up on a stalled connection (under 1 KB/s
    // for a minute) instead of waiting forever.
    if (const std::string curl = system32_exe("curl.exe"); !curl.empty()) {
        ProcessSpec spec{curl,
                         {"--fail", "--location", "--silent", "--show-error", "--retry", "2", "--connect-timeout", "30",
                          "--speed-limit", "1024", "--speed-time", "60", "--output", tmp, url},
                         parent_dir(dest_path)};
        std::string out;
        ok = run_capture(spec, 60u * 60u * 1000u, out, 64u * 1024u, cancel) == 0 && file_exists(tmp);
    }
    if (!ok && !cancelled(cancel)) {
        // Fallback: the system's own downloader (follows the Windows proxy settings).
        remove_file(tmp);
        AbortableBinding binding(cancel);
        const HRESULT hr =
            URLDownloadToFileW(nullptr, win::widen(url).c_str(), win::widen(tmp).c_str(), 0, &binding);
        ok = SUCCEEDED(hr) && file_exists(tmp) && !cancelled(cancel);
    }
    if (!ok) {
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

bool extract_zip_member(const std::string& zip_path, const std::string& member_name, const std::string& dest_dir,
                        const std::atomic<bool>* cancel)
{
    namespace fs = std::filesystem;
    const std::string tar = system32_exe("tar.exe");
    if (tar.empty())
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
        if (cancelled(cancel))
            break;
        fs::remove_all(fs::path(win::widen(work)), ec);
        ec.clear();
        create_dirs(work);
        ProcessSpec spec{tar, {"-xf", zip_path, "-C", work}, work};
        if (only_member)
            spec.args.push_back("*" + member_name);
        std::string out;
        if (run_capture(spec, 600000, out, 64u * 1024u, cancel) == 0 && find_and_move()) {
            found = true;
            break;
        }
    }
    fs::remove_all(fs::path(win::widen(work)), ec);
    return found;
}

} // namespace gmm::platform
