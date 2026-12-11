// Windows-only checks of the platform layer, run under Wine in CI or on a PC:
// UTF-8 paths, child processes (spawn, stdout pipe, argument quoting, kill and
// timeouts through the job object), the waveOut device and the XInput loader.
// The test binary doubles as its own child process (--child-*).
#include "platform/audio_output.hpp"
#include "platform/files.hpp"
#include "platform/input_device.hpp"
#include "platform/process.hpp"

#include <windows.h>
#include <shellapi.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

using namespace gmm::platform;

namespace {
int g_failures = 0;
#define EXPECT(c)                                                                 \
    do {                                                                          \
        if (!(c)) {                                                               \
            std::fprintf(stderr, "FAILED: %s (%s:%d)\n", #c, __FILE__, __LINE__); \
            ++g_failures;                                                         \
        }                                                                         \
    } while (0)

std::string self_path()
{
    wchar_t buf[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    const int len = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), out.data(), len, nullptr, nullptr);
    return out;
}
} // namespace

int main(int argc, char** argv)
{
    // Child modes. argv here is the ANSI view; arguments are checked via the wide command line.
    if (argc >= 2 && std::string(argv[1]) == "--child-echo") {
        int wargc = 0;
        LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
        for (int i = 2; i < wargc; ++i) {
            const int len = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
            std::string a(static_cast<std::size_t>(len > 0 ? len - 1 : 0), '\0');
            WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, a.data(), len, nullptr, nullptr);
            std::fwrite(a.data(), 1, a.size(), stdout);
            std::fputc('\n', stdout);
        }
        return 7;
    }
    if (argc >= 2 && std::string(argv[1]) == "--child-sleep") {
        std::this_thread::sleep_for(std::chrono::seconds(60));
        return 0;
    }

    // Files with non-ASCII names (UTF-8 in, UTF-16 to Windows).
    const std::string dir = join(module_directory(), "gmm_wintest_\xC3\xA9\xE2\x99\xAA");
    EXPECT(create_dirs(dir));
    const std::string f = join(dir, "caf\xC3\xA9.txt");
    EXPECT(write_text_file(f, "Name=https://example.invalid/\xE2\x99\xAA\n"));
    const auto back = read_text_file(f);
    EXPECT(back && *back == "Name=https://example.invalid/\xE2\x99\xAA\n");
    EXPECT(file_exists(f) && file_mtime(f).has_value() && file_size(f).value_or(0) > 0);
    EXPECT(list_files(dir).size() == 1);
    EXPECT(remove_file(f) && !file_exists(f));
    EXPECT(is_absolute("C:\\x") && !is_absolute("x\\y"));

    // Spawn: stdout pipe, exit code, argument quoting round trip.
    const std::string self = self_path();
    std::string out;
    const std::vector<std::string> args = {"--child-echo", "plain", "with space", "quote\"inside",
                                           "trailing\\", "a\\\\\"b", "", "\xE2\x99\xAA uni"};
    const int rc = run_capture(ProcessSpec{self, args, ""}, 20000, out);
    EXPECT(rc == 7);
    // Windows programs (yt-dlp too) print CRLF; the mod's parsers trim it.
    std::string lf;
    for (char c : out)
        if (c != '\r')
            lf += c;
    out = lf;
    std::string expect;
    for (std::size_t i = 1; i < args.size(); ++i)
        expect += args[i] + "\n";
    EXPECT(out == expect);
    if (out != expect)
        std::fprintf(stderr, "got:\n%s\nexpected:\n%s\n", out.c_str(), expect.c_str());

    // Timeout kills the child (and its job).
    const auto t0 = std::chrono::steady_clock::now();
    EXPECT(run_capture(ProcessSpec{self, {"--child-sleep"}, ""}, 800, out) == -1);
    EXPECT(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(10));

    // kill() unblocks a reader.
    auto child = spawn(ProcessSpec{self, {"--child-sleep"}, ""});
    EXPECT(child != nullptr);
    if (child) {
        std::thread killer([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            child->kill();
        });
        char buf[64];
        EXPECT(child->read(buf, sizeof(buf)) == 0);
        killer.join();
        EXPECT(child->wait(5000) != -1);
    }
    EXPECT(spawn(ProcessSpec{join(dir, "missing.exe"), {}, ""}) == nullptr);

    // Devices: must not crash or hang, with or without hardware.
    auto input = create_input_device();
    EXPECT(input != nullptr);
    auto audio = create_audio_output();
    std::atomic<int> callbacks{0};
    const bool started = audio->start(48000, 120, [&](std::int16_t* o, std::size_t n) {
        std::fill(o, o + n * 2, std::int16_t{0});
        ++callbacks;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    audio->stop();
    std::printf("waveOut: %s, %d callbacks\n", started ? "opened" : "no device", callbacks.load());
    if (started)
        EXPECT(callbacks.load() > 0);

    std::printf("windows platform test: %s\n", g_failures == 0 ? "PASSED" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
