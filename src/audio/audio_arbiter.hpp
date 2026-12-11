// Exactly one music source is audible at a time.
//
// Rule (the V3 unified rule, already in force in V1): the most recent focus
// request wins; the previous holder is suspended (focus_lost) and keeps its
// state. Releasing focus does not resume anything automatically, so a source
// the player moved away from never starts playing again by surprise.
#pragma once

#include "audio/playback.hpp"

#include <atomic>
#include <mutex>
#include <vector>

namespace gmm {

class AudioArbiter {
public:
    void add(IPlaybackSource* src);
    void remove(IPlaybackSource* src);

    // Game thread.
    void request_focus(IPlaybackSource* src);
    void release_focus(IPlaybackSource* src);
    void release_all();

    IPlaybackSource* focused() const noexcept { return focused_.load(std::memory_order_acquire); }
    bool has_focus(const IPlaybackSource* src) const noexcept { return focused() == src; }

private:
    std::mutex mu_;
    std::vector<IPlaybackSource*> sources_;
    std::atomic<IPlaybackSource*> focused_{nullptr};
};

} // namespace gmm
