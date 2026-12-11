#include "audio/mixer.hpp"

#include "audio/pcm_ring.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace gmm {

namespace {
constexpr std::uint64_t kHeartbeatTimeoutMs = 400;
constexpr float kFadePerFrame = 1.0f / (Mixer::kSampleRate * 0.015f);   // 15 ms fades
} // namespace

std::uint64_t Mixer::steady_ms()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
}

void Mixer::render(std::int16_t* out, std::size_t frames)
{
    IPlaybackSource* src = arbiter_.focused();
    PcmRing* ring = src ? src->pcm() : nullptr;

    const std::uint64_t hb = last_heartbeat_ms_.load(std::memory_order_acquire);
    const bool alive = hb != 0 && clock_() - hb < kHeartbeatTimeoutMs;
    const bool audible = ring && alive && !muted_.load(std::memory_order_relaxed);

    if (src != last_source_) {
        // A source switch always starts from silence.
        current_gain_ = 0.0f;
        last_source_ = src;
    }
    const float target = audible ? std::clamp(src->gain() * master_.load(std::memory_order_relaxed), 0.0f, 1.0f) : 0.0f;

    if (scratch_.size() < frames * 2)
        scratch_.resize(frames * 2);
    std::size_t got = 0;
    // While not audible the ring is left untouched (a paused game keeps its place).
    if (ring && (audible || current_gain_ > 0.0f)) {
        got = ring->read(scratch_.data(), frames);
        if (got < frames && audible)
            underruns_.fetch_add(1, std::memory_order_relaxed);
    }
    std::fill(scratch_.begin() + static_cast<std::ptrdiff_t>(got * 2),
              scratch_.begin() + static_cast<std::ptrdiff_t>(frames * 2), std::int16_t{0});

    for (std::size_t i = 0; i < frames; ++i) {
        if (current_gain_ < target)
            current_gain_ = std::min(target, current_gain_ + kFadePerFrame);
        else if (current_gain_ > target)
            current_gain_ = std::max(target, current_gain_ - kFadePerFrame);
        // Perceptual curve: gain^2 keeps low volume settings usable.
        const float g = current_gain_ * current_gain_;
        for (int ch = 0; ch < 2; ++ch) {
            const float v = static_cast<float>(scratch_[i * 2 + ch]) * g;
            out[i * 2 + ch] = static_cast<std::int16_t>(std::clamp(v, -32768.0f, 32767.0f));
        }
    }
}

} // namespace gmm
