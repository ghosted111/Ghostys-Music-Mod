// Windows child processes for yt-dlp / ffmpeg: no console window, stdout
// through a pipe, and a job object so killing one ends everything it started
// (and the game closing ends them too).
#include "platform/process.hpp"
#include "platform/win/win_util.hpp"

#include <atomic>
#include <mutex>

namespace gmm::platform {

std::string quote_windows_arg(const std::string& arg)
{
    if (!arg.empty() && arg.find_first_of(" \t\n\v\"") == std::string::npos)
        return arg;
    std::string out = "\"";
    std::size_t backslashes = 0;
    for (char c : arg) {
        if (c == '\\') {
            ++backslashes;
        } else if (c == '"') {
            out.append(backslashes * 2 + 1, '\\');
            out.push_back('"');
            backslashes = 0;
        } else {
            out.append(backslashes, '\\');
            out.push_back(c);
            backslashes = 0;
        }
    }
    out.append(backslashes * 2, '\\');
    out.push_back('"');
    return out;
}

namespace {

class WinChild final : public ChildProcess {
public:
    WinChild(HANDLE process, HANDLE job, HANDLE out_read) : process_(process), job_(job), out_(out_read) {}
    ~WinChild() override
    {
        kill();
        if (out_)
            CloseHandle(out_);
        if (process_)
            CloseHandle(process_);
        if (job_)
            CloseHandle(job_);
    }
    std::size_t read(void* buf, std::size_t n) override
    {
        DWORD got = 0;
        if (!ReadFile(out_, buf, static_cast<DWORD>(n > 0x10000000 ? 0x10000000 : n), &got, nullptr))
            return 0;
        return got;
    }
    void kill() override
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (killed_)
            return;
        killed_ = true;
        if (job_)
            TerminateJobObject(job_, 1);
        else if (process_)
            TerminateProcess(process_, 1);
    }
    int wait(std::uint32_t timeout_ms) override
    {
        if (WaitForSingleObject(process_, timeout_ms) != WAIT_OBJECT_0)
            return -1;
        DWORD code = 0;
        if (!GetExitCodeProcess(process_, &code))
            return -1;
        return static_cast<int>(code);
    }

private:
    HANDLE process_;
    HANDLE job_;
    HANDLE out_;
    std::mutex mu_;
    bool killed_ = false;
};

} // namespace

std::unique_ptr<ChildProcess> spawn(const ProcessSpec& spec)
{
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 1 << 16))
        return nullptr;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, 0, nullptr);

    std::string cmd = quote_windows_arg(spec.exe);
    for (const auto& a : spec.args) {
        cmd.push_back(' ');
        cmd += quote_windows_arg(a);
    }
    std::wstring wcmd = win::widen(cmd);
    const std::wstring wexe = win::widen(spec.exe);
    const std::wstring wcwd = win::widen(spec.cwd);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr;
    si.hStdError = nul;
    si.hStdInput = nul;

    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
    }

    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(wexe.c_str(), wcmd.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr,
                                   wcwd.empty() ? nullptr : wcwd.c_str(), &si, &pi);
    CloseHandle(wr);
    if (nul && nul != INVALID_HANDLE_VALUE)
        CloseHandle(nul);
    if (!ok) {
        CloseHandle(rd);
        if (job)
            CloseHandle(job);
        return nullptr;
    }
    if (job && !AssignProcessToJobObject(job, pi.hProcess)) {
        CloseHandle(job);
        job = nullptr;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    return std::make_unique<WinChild>(pi.hProcess, job, rd);
}

int run_capture(const ProcessSpec& spec, std::uint32_t timeout_ms, std::string& out, std::size_t max_out,
                const std::atomic<bool>* cancel)
{
    out.clear();
    auto child = spawn(spec);
    if (!child)
        return -1;
    std::atomic<bool> done{false};
    std::atomic<bool> timed_out{false};
    ChildProcess* raw = child.get();
    HANDLE timer_thread = nullptr;
    struct Ctx {
        std::atomic<bool>* done;
        std::atomic<bool>* timed_out;
        const std::atomic<bool>* cancel;
        ChildProcess* child;
        DWORD timeout;
    } ctx{&done, &timed_out, cancel, raw, timeout_ms};
    timer_thread = CreateThread(
        nullptr, 0,
        [](LPVOID p) -> DWORD {
            auto* c = static_cast<Ctx*>(p);
            const ULONGLONG deadline = GetTickCount64() + c->timeout;
            while (!c->done->load() && GetTickCount64() < deadline && !(c->cancel && c->cancel->load()))
                Sleep(20);
            if (!c->done->load()) {
                c->timed_out->store(true);
                c->child->kill();
            }
            return 0;
        },
        &ctx, 0, nullptr);
    char buf[4096];
    while (true) {
        const std::size_t n = child->read(buf, sizeof(buf));
        if (n == 0)
            break;
        if (out.size() < max_out)
            out.append(buf, n);
    }
    const int rc = child->wait(timeout_ms);
    done.store(true);
    if (timer_thread) {
        WaitForSingleObject(timer_thread, INFINITE);
        CloseHandle(timer_thread);
    }
    // A killed child reports the exit code it was killed with; the contract is -1.
    return timed_out.load() ? -1 : rc;
}

} // namespace gmm::platform
