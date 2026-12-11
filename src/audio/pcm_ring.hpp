// Single-producer / single-consumer ring of interleaved stereo int16 frames.
// Producer: a decoder thread. Consumer: the audio device thread. Lock-free.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace gmm {

class PcmRing {
public:
    explicit PcmRing(std::size_t frames_pow2 = 1u << 16)
    {
        std::size_t cap = 1;
        while (cap < frames_pow2)
            cap <<= 1;
        cap_ = cap;
        data_.assign(cap_ * 2, 0);
    }

    std::size_t capacity() const noexcept { return cap_; }

    std::size_t available() const noexcept
    {
        return static_cast<std::size_t>(write_.load(std::memory_order_acquire) - read_.load(std::memory_order_acquire));
    }
    std::size_t space() const noexcept { return cap_ - available(); }

    // Producer: writes up to `frames`; returns how many fit.
    std::size_t write(const std::int16_t* src, std::size_t frames) noexcept
    {
        const std::uint64_t w = write_.load(std::memory_order_relaxed);
        const std::uint64_t r = read_.load(std::memory_order_acquire);
        const std::size_t n = std::min(frames, cap_ - static_cast<std::size_t>(w - r));
        for (std::size_t i = 0; i < n;) {
            const std::size_t pos = static_cast<std::size_t>((w + i) & (cap_ - 1));
            const std::size_t chunk = std::min(n - i, cap_ - pos);
            std::memcpy(&data_[pos * 2], src + i * 2, chunk * 2 * sizeof(std::int16_t));
            i += chunk;
        }
        write_.store(w + n, std::memory_order_release);
        return n;
    }

    // Consumer: reads up to `frames`; returns how many were available.
    std::size_t read(std::int16_t* dst, std::size_t frames) noexcept
    {
        const std::uint64_t r = read_.load(std::memory_order_relaxed);
        const std::uint64_t w = write_.load(std::memory_order_acquire);
        const std::size_t n = std::min(frames, static_cast<std::size_t>(w - r));
        for (std::size_t i = 0; i < n;) {
            const std::size_t pos = static_cast<std::size_t>((r + i) & (cap_ - 1));
            const std::size_t chunk = std::min(n - i, cap_ - pos);
            std::memcpy(dst + i * 2, &data_[pos * 2], chunk * 2 * sizeof(std::int16_t));
            i += chunk;
        }
        read_.store(r + n, std::memory_order_release);
        return n;
    }

    // Drops everything queued. Call only while the producer is stopped.
    void clear() noexcept { read_.store(write_.load(std::memory_order_acquire), std::memory_order_release); }

    // Total frames the consumer has taken (playback position counter).
    std::uint64_t frames_consumed() const noexcept { return read_.load(std::memory_order_acquire); }

private:
    std::size_t cap_ = 0;
    std::vector<std::int16_t> data_;
    std::atomic<std::uint64_t> write_{0};
    std::atomic<std::uint64_t> read_{0};
};

} // namespace gmm
