// The device the mod's own sources (YouTube station; V2 on-demand songs) play through.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

namespace gmm::platform {

// Called on the audio thread: fill `frames` interleaved stereo int16 frames.
using RenderFn = std::function<void(std::int16_t* out, std::size_t frames)>;

class AudioOutput {
public:
    virtual ~AudioOutput() = default;
    virtual bool start(int sample_rate, int buffer_ms, RenderFn render) = 0;
    virtual void stop() = 0;
    virtual bool running() const = 0;
};

std::unique_ptr<AudioOutput> create_audio_output();

} // namespace gmm::platform
