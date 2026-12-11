// Child processes (yt-dlp, ffmpeg). Never call these on the game thread.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace gmm::platform {

struct ProcessSpec {
    std::string exe;                    // full path
    std::vector<std::string> args;      // not including argv[0]
    std::string cwd;                    // empty = inherit
};

class ChildProcess {
public:
    virtual ~ChildProcess() = default;
    // Blocking read from the child's stdout. Returns 0 at end of stream or error.
    virtual std::size_t read(void* buf, std::size_t n) = 0;
    // Ends the child (and anything it started) now.
    virtual void kill() = 0;
    // Waits for exit; -1 on timeout or failure.
    virtual int wait(std::uint32_t timeout_ms) = 0;
};

// stdout is captured; stderr is discarded; no console window.
std::unique_ptr<ChildProcess> spawn(const ProcessSpec& spec);

// Runs to completion, or until the timeout or `cancel` (when given and set to
// true), which kill the child. Returns the exit code, or -1 if it was killed
// that way or could not start.
int run_capture(const ProcessSpec& spec, std::uint32_t timeout_ms, std::string& out, std::size_t max_out = 8u << 20,
                const std::atomic<bool>* cancel = nullptr);

// Quoting used to build a Windows command line (exposed for tests).
std::string quote_windows_arg(const std::string& arg);

} // namespace gmm::platform
