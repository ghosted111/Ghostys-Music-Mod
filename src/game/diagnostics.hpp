// Radio probe: compact log of every radio state change, plus a one-time dump
// of the live station table. This is how V1 behaviour that can only be seen
// in game (headphone gating, emitter hand-over on vehicle exit) gets verified.
#pragma once

#include "radio/radio_snapshot.hpp"

#include <vector>

namespace gmm {

class RadioProbe {
public:
    explicit RadioProbe(bool enabled) : enabled_(enabled) {}
    void observe(const IGame& game, const RadioSnapshot& snap, const std::vector<RadioEvent>& events);

private:
    bool enabled_;
    bool dumped_table_ = false;
    bool have_last_ = false;
    RadioSnapshot last_{};
};

} // namespace gmm
