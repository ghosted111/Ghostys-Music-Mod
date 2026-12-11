// V1 portable radio: the native radio outside vehicles, without headphones.
//
// Policy (game thread, ~10 Hz):
//  * The player's own choice ("intent") decides whether the radio should play.
//    Leaving a vehicle with the radio on keeps it on; switching the radio OFF
//    (wheel, script, anything) is respected and never fought.
//  * On foot, while the intent is "on" and the game radio is off, the mod asks
//    the game's own player radio to turn on (AUDIO::_TURN_PLAYER_RADIO_ON).
//    It re-tries a bounded number of times, then reports the activation as not
//    effective instead of spamming the game.
//  * Nothing is written while the player is dead, in a cutscene or faded out.
//  * The station itself is chosen by the game (and its native wheel). The mod
//    does not create a radio player of its own for native stations, so there
//    is never a second copy of a native station's audio.
#pragma once

#include "core/config.hpp"
#include "radio/radio_snapshot.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gmm {

class PortableRadio {
public:
    enum class Status {
        Disabled,       // feature or mode off
        Idle,           // nothing to do (in a vehicle, or the player wants the radio off)
        Active,         // on foot and the native radio is on
        Activating,     // asked the game, waiting for it to take effect
        Ineffective,    // the game ignored every attempt (see diagnostics)
        Suspended,      // cutscene / dead / faded
    };

    explicit PortableRadio(const Config& cfg);

    // One poll. `events` are the observer's transitions for this snapshot.
    void update(IGame& game, const RadioSnapshot& snap, const std::vector<RadioEvent>& events);

    // The bound "toggle portable radio" input.
    void toggle_requested();
    // Another module (hotkey YouTube mode) needs the native radio silent / back.
    void hold_native_off(IGame& game, const RadioSnapshot& snap, bool hold);

    // Called from plugin shutdown on the game thread.
    void shutdown(IGame& game, const RadioSnapshot& snap);

    Status status() const noexcept { return status_; }
    std::optional<bool> intent() const noexcept { return intent_; }
    std::uint32_t last_station() const noexcept { return last_station_; }
    int attempts() const noexcept { return attempts_; }
    bool we_turned_it_on() const noexcept { return we_turned_on_; }

    static const char* to_string(Status s) noexcept;

private:
    void set_status(Status s, const char* why);
    void handle_events(const RadioSnapshot& snap, const std::vector<RadioEvent>& events);
    void enforce(IGame& game, const RadioSnapshot& snap);
    bool in_grace(double now) const noexcept { return now < grace_until_; }

    bool enabled_;
    bool observe_only_;
    bool respect_off_;
    bool suspend_in_cutscenes_;
    bool restore_on_unload_;
    double retry_s_;
    int max_attempts_;

    Status status_ = Status::Idle;
    std::optional<bool> intent_;          // unknown until the player shows a choice
    std::uint32_t last_station_ = 0;      // last station heard anywhere
    double grace_until_ = 0.0;            // transition window: radio off here is not a choice
    double next_attempt_ = 0.0;
    double last_attempt_ = -1e9;
    int attempts_ = 0;
    bool we_turned_on_ = false;
    bool pending_toggle_ = false;
    bool held_off_ = false;               // hotkey YouTube mode holds the native radio off
    bool held_restore_ = false;           // it was on when the hold began
};

} // namespace gmm
