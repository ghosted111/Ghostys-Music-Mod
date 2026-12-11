// Linux/test build: a device that pulls audio at real-time pace and discards it,
// so the whole pipeline (decoder -> ring -> mixer) runs exactly as on Windows.
#include "platform/audio_output.hpp"

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

namespace gmm::platform {

namespace {

class NullAudioOutput final : public AudioOutput {
public:
    ~NullAudioOutput() override { stop(); }
    bool start(int sample_rate, int buffer_ms, RenderFn render) override
    {
        stop();
        running_.store(true);
        thread_ = std::thread([this, sample_rate, buffer_ms, render = std::move(render)] {
            const std::size_t frames = static_cast<std::size_t>(sample_rate) * static_cast<std::size_t>(buffer_ms) / 4000u;
            std::vector<std::int16_t> buf(frames * 2);
            const auto period = std::chrono::microseconds(static_cast<long long>(frames) * 1000000 / sample_rate);
            auto next = std::chrono::steady_clock::now();
            while (running_.load()) {
                render(buf.data(), frames);
                next += period;
                std::this_thread::sleep_until(next);
            }
        });
        return true;
    }
    void stop() override
    {
        running_.store(false);
        if (thread_.joinable())
            thread_.join();
    }
    bool running() const override { return running_.load(); }

private:
    std::atomic<bool> running_{false};
    std::thread thread_;
};

} // namespace

std::unique_ptr<AudioOutput> create_audio_output()
{
    return std::make_unique<NullAudioOutput>();
}

} // namespace gmm::platform
