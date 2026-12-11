// Thread-safe logging. Any thread may log; lines reach the VISE host log only
// from the game thread (drain_to_host), and the mod's own file immediately.
#pragma once

#include <cstdarg>
#include <functional>
#include <string>
#include <string_view>

#if defined(__MINGW32__)
#define GMM_PRINTF_ARCHETYPE gnu_printf   // built with __USE_MINGW_ANSI_STDIO=1
#else
#define GMM_PRINTF_ARCHETYPE printf
#endif

namespace gmm::log {

enum class Level { Debug, Info, Warn, Error };

using HostSink = std::function<void(Level, std::string_view)>;

void open_file(const std::string& utf8_path);   // empty = no file
void close_file();
void set_min_level(Level lvl);

void write(Level lvl, std::string_view msg);
void writef(Level lvl, const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(GMM_PRINTF_ARCHETYPE, 2, 3)))
#endif
    ;

// Moves queued lines to the host log. Call on the game thread only.
void drain_to_host(const HostSink& sink, std::size_t max_lines = 64);

// For tests: everything written since the last call.
std::string take_test_capture();
void enable_test_capture(bool on);

} // namespace gmm::log

#define GMM_LOGD(...) ::gmm::log::writef(::gmm::log::Level::Debug, __VA_ARGS__)
#define GMM_LOGI(...) ::gmm::log::writef(::gmm::log::Level::Info, __VA_ARGS__)
#define GMM_LOGW(...) ::gmm::log::writef(::gmm::log::Level::Warn, __VA_ARGS__)
#define GMM_LOGE(...) ::gmm::log::writef(::gmm::log::Level::Error, __VA_ARGS__)
