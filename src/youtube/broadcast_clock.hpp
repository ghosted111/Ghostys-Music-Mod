// "Live station" timing for a playlist: the station keeps going while nobody
// listens, so tuning back in lands in the song that is playing now, the way
// the game's own stations behave. Costs nothing while tuned away: it is just
// arithmetic on track lengths.
#pragma once

#include <cstddef>
#include <functional>

namespace gmm {

class BroadcastClock {
public:
    using DurationFn = std::function<double(std::size_t slot)>;   // seconds; <= 0 = unknown

    static constexpr double kUnknownDuration = 240.0;

    void start(std::size_t slots, std::size_t first_slot, double now);
    bool started() const noexcept { return slots_ > 0; }
    std::size_t slots() const noexcept { return slots_; }

    // Advances past finished tracks and returns the current slot and offset.
    struct Position {
        std::size_t slot = 0;
        double offset = 0.0;
    };
    Position at(double now, const DurationFn& duration);

    // Player actions / real end of a track.
    void jump(std::size_t slot, double now, double offset = 0.0);
    void next(double now);
    // Previous: restart the track if more than 5 s in, otherwise go back one.
    void previous(double now, const DurationFn& duration);

    // Hold time still (continue_when_tuned_away = 0).
    void pause(double now);
    void resume(double now);
    bool paused() const noexcept { return paused_; }

private:
    std::size_t slots_ = 0;
    std::size_t slot_ = 0;
    double slot_started_ = 0.0;   // wall time at which `slot_` was at offset 0
    bool paused_ = false;
    double paused_offset_ = 0.0;
};

} // namespace gmm
