// Polls the game (game thread only) and turns raw state into transitions.
#pragma once

#include "radio/radio_snapshot.hpp"

#include <vector>

namespace gmm {

class RadioObserver {
public:
    // Reads every value the radio modules need, in one pass.
    static RadioSnapshot read(const IGame& game, double now);

    // Compares with the previous snapshot. The first call reports PlayerAvailable only.
    std::vector<RadioEvent> update(const RadioSnapshot& snap);

    const RadioSnapshot& last() const noexcept { return last_; }
    bool has_last() const noexcept { return has_last_; }

private:
    RadioSnapshot last_{};
    bool has_last_ = false;
};

} // namespace gmm
