// Renders the focused source to the audio device, with click-free fades,
// master volume, and a heartbeat: if the game stops ticking (pause menu,
// loading, a hang) the mod's music fades out instead of playing on alone.
#pragma once

#include "audio/audio_arbiter.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gmm {

class Mixer {
public:
    static constexpr int kSampleRate = 48000;

    explicit Mixer(const AudioArbiter& arbiter) : arbiter_(arbiter) {}

    // Audio thread.
    void render(std::int16_t* out, std::size_t frames);

    // Game thread.
    void heartbeat(std::uint64_t now_ms) noexcept { last_heartbeat_ms_.store(now_ms, std::memory_order_release); }
    void set_master_volume(float v) noexcept { master_.store(v, std::memory_order_relaxed); }
    float master_volume() const noexcept { return master_.load(std::memory_order_relaxed); }
    void set_muted(bool m) noexcept { muted_.store(m, std::memory_order_relaxed); }

    // Clock used for the heartbeat check (injectable for tests).
    void set_clock(std::uint64_t (*now_ms)()) noexcept { clock_ = now_ms; }
    static std::uint64_t steady_ms();

    std::uint64_t underruns() const noexcept { return underruns_.load(std::memory_order_relaxed); }

private:
    const AudioArbiter& arbiter_;
    std::atomic<float> master_{1.0f};
    std::atomic<bool> muted_{false};
    std::atomic<std::uint64_t> last_heartbeat_ms_{0};
    std::atomic<std::uint64_t> underruns_{0};
    std::uint64_t (*clock_)() = &Mixer::steady_ms;
    float current_gain_ = 0.0f;
    const IPlaybackSource* last_source_ = nullptr;
    std::vector<std::int16_t> scratch_;
};

} // namespace gmm
