// waveOut output on its own thread: 4 rotating buffers, event-driven.
// Shared-mode, default device, no COM, nothing on the game's threads.
#include "platform/audio_output.hpp"
#include "platform/win/win_util.hpp"

#include <mmsystem.h>

#include <atomic>
#include <thread>
#include <vector>

namespace gmm::platform {

namespace {

class WaveOutOutput final : public AudioOutput {
public:
    ~WaveOutOutput() override { stop(); }

    bool start(int sample_rate, int buffer_ms, RenderFn render) override
    {
        stop();
        event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!event_)
            return false;
        WAVEFORMATEX fmt{};
        fmt.wFormatTag = WAVE_FORMAT_PCM;
        fmt.nChannels = 2;
        fmt.nSamplesPerSec = static_cast<DWORD>(sample_rate);
        fmt.wBitsPerSample = 16;
        fmt.nBlockAlign = 4;
        fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
        if (waveOutOpen(&wo_, WAVE_MAPPER, &fmt, reinterpret_cast<DWORD_PTR>(event_), 0, CALLBACK_EVENT) !=
            MMSYSERR_NOERROR) {
            CloseHandle(event_);
            event_ = nullptr;
            return false;
        }
        frames_per_buffer_ = static_cast<std::size_t>(sample_rate) * static_cast<std::size_t>(buffer_ms) / 4000u;
        if (frames_per_buffer_ < 256)
            frames_per_buffer_ = 256;
        for (auto& b : buffers_) {
            b.samples.assign(frames_per_buffer_ * 2, 0);
            b.hdr = WAVEHDR{};
            b.hdr.lpData = reinterpret_cast<LPSTR>(b.samples.data());
            b.hdr.dwBufferLength = static_cast<DWORD>(frames_per_buffer_ * 4);
            waveOutPrepareHeader(wo_, &b.hdr, sizeof(WAVEHDR));
            b.hdr.dwFlags |= WHDR_DONE;
        }
        running_.store(true);
        render_ = std::move(render);
        thread_ = std::thread([this] { loop(); });
        return true;
    }

    void stop() override
    {
        if (!running_.exchange(false)) {
            return;
        }
        SetEvent(event_);
        if (thread_.joinable())
            thread_.join();
        waveOutReset(wo_);
        for (auto& b : buffers_)
            waveOutUnprepareHeader(wo_, &b.hdr, sizeof(WAVEHDR));
        waveOutClose(wo_);
        wo_ = nullptr;
        CloseHandle(event_);
        event_ = nullptr;
    }

    bool running() const override { return running_.load(); }

private:
    struct Buffer {
        WAVEHDR hdr{};
        std::vector<std::int16_t> samples;
    };

    void loop()
    {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        while (running_.load()) {
            for (auto& b : buffers_) {
                if (!running_.load())
                    break;
                if (b.hdr.dwFlags & WHDR_DONE) {
                    render_(b.samples.data(), frames_per_buffer_);
                    b.hdr.dwFlags &= ~static_cast<DWORD>(WHDR_DONE);
                    waveOutWrite(wo_, &b.hdr, sizeof(WAVEHDR));
                }
            }
            WaitForSingleObject(event_, 100);
        }
    }

    HWAVEOUT wo_ = nullptr;
    HANDLE event_ = nullptr;
    std::size_t frames_per_buffer_ = 0;
    Buffer buffers_[4];
    RenderFn render_;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

} // namespace

std::unique_ptr<AudioOutput> create_audio_output()
{
    return std::make_unique<WaveOutOutput>();
}

} // namespace gmm::platform
