#include "core/log.hpp"

#include "platform/files.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <deque>
#include <mutex>

namespace gmm::log {

namespace {

struct State {
    std::mutex mu;
    std::FILE* file = nullptr;
    Level min_level = Level::Info;
    std::deque<std::pair<Level, std::string>> pending;
    bool capture = false;
    std::string captured;
};

State& state()
{
    static State s;
    return s;
}

const char* tag(Level l)
{
    switch (l) {
    case Level::Debug: return "DBG";
    case Level::Info: return "INF";
    case Level::Warn: return "WRN";
    case Level::Error: return "ERR";
    }
    return "INF";
}

constexpr std::size_t kMaxPending = 512;

} // namespace

void open_file(const std::string& utf8_path)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    if (s.file) {
        std::fclose(s.file);
        s.file = nullptr;
    }
    if (!utf8_path.empty())
        s.file = platform::open_file_utf8(utf8_path, "w");
}

void close_file()
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    if (s.file) {
        std::fclose(s.file);
        s.file = nullptr;
    }
}

void set_min_level(Level lvl)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    s.min_level = lvl;
}

void write(Level lvl, std::string_view msg)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    if (lvl < s.min_level)
        return;
    if (s.file) {
        const auto now = std::chrono::system_clock::now();
        const std::time_t t = std::chrono::system_clock::to_time_t(now);
        std::tm tm{};
#if defined(_WIN32)
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
        std::fprintf(s.file, "%02d:%02d:%02d.%03d [%s] %.*s\n", tm.tm_hour, tm.tm_min, tm.tm_sec,
                     static_cast<int>(ms), tag(lvl), static_cast<int>(msg.size()), msg.data());
        std::fflush(s.file);
    }
    if (s.capture) {
        s.captured.append(tag(lvl)).append(" ").append(msg).append("\n");
    }
    if (s.pending.size() >= kMaxPending)
        s.pending.pop_front();
    s.pending.emplace_back(lvl, std::string(msg));
}

void writef(Level lvl, const char* fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    write(lvl, std::string_view(buf, static_cast<std::size_t>(n) < sizeof(buf) ? static_cast<std::size_t>(n) : sizeof(buf) - 1));
}

void drain_to_host(const HostSink& sink, std::size_t max_lines)
{
    std::deque<std::pair<Level, std::string>> batch;
    {
        auto& s = state();
        std::lock_guard<std::mutex> lk(s.mu);
        while (!s.pending.empty() && batch.size() < max_lines) {
            batch.push_back(std::move(s.pending.front()));
            s.pending.pop_front();
        }
    }
    if (!sink)
        return;
    for (auto& [lvl, line] : batch)
        sink(lvl, "ghostys-music: " + line);
}

std::string take_test_capture()
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    std::string out;
    out.swap(s.captured);
    return out;
}

void enable_test_capture(bool on)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mu);
    s.capture = on;
    s.captured.clear();
}

} // namespace gmm::log
