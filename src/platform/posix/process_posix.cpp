// POSIX child processes: used by the Linux build of the tests (and the VISE
// Linux runner). Same contract as the Windows version.
#include "platform/process.hpp"

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <thread>

namespace gmm::platform {

namespace {

class PosixChild final : public ChildProcess {
public:
    PosixChild(pid_t pid, int fd) : pid_(pid), fd_(fd) {}
    ~PosixChild() override
    {
        kill();
        (void)wait(2000);
        if (fd_ >= 0)
            ::close(fd_);
    }
    std::size_t read(void* buf, std::size_t n) override
    {
        while (true) {
            const ssize_t r = ::read(fd_, buf, n);
            if (r > 0)
                return static_cast<std::size_t>(r);
            if (r < 0 && errno == EINTR)
                continue;
            return 0;
        }
    }
    void kill() override
    {
        if (!exited_.load() && pid_ > 0)
            ::kill(-pid_, SIGKILL);   // the whole process group
    }
    int wait(std::uint32_t timeout_ms) override
    {
        if (exited_.load())
            return code_;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
        while (true) {
            int status = 0;
            const pid_t r = ::waitpid(pid_, &status, WNOHANG);
            if (r == pid_) {
                exited_.store(true);
                code_ = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                return code_;
            }
            if (r < 0)
                return -1;
            if (std::chrono::steady_clock::now() >= deadline)
                return -1;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

private:
    pid_t pid_;
    int fd_;
    std::atomic<bool> exited_{false};
    int code_ = -1;
};

} // namespace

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

std::unique_ptr<ChildProcess> spawn(const ProcessSpec& spec)
{
    int fds[2];
    if (::pipe(fds) != 0)
        return nullptr;
    const pid_t pid = ::fork();
    if (pid < 0) {
        ::close(fds[0]);
        ::close(fds[1]);
        return nullptr;
    }
    if (pid == 0) {
        ::setpgid(0, 0);
        ::dup2(fds[1], STDOUT_FILENO);
        const int devnull = ::open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            ::dup2(devnull, STDIN_FILENO);
            ::dup2(devnull, STDERR_FILENO);
        }
        ::close(fds[0]);
        ::close(fds[1]);
        if (!spec.cwd.empty() && ::chdir(spec.cwd.c_str()) != 0) {
            // keep the current directory
        }
        std::vector<char*> argv;
        argv.push_back(const_cast<char*>(spec.exe.c_str()));
        for (const auto& a : spec.args)
            argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        ::execv(spec.exe.c_str(), argv.data());
        ::_exit(127);
    }
    ::setpgid(pid, pid);
    ::close(fds[1]);
    return std::make_unique<PosixChild>(pid, fds[0]);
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
    std::thread watchdog([&] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
        while (!done.load() && std::chrono::steady_clock::now() < deadline && !(cancel && cancel->load()))
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        if (!done.load()) {
            timed_out.store(true);
            raw->kill();
        }
    });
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
    watchdog.join();
    return timed_out.load() ? -1 : rc;
}

} // namespace gmm::platform
