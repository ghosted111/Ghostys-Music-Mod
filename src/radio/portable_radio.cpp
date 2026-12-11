#include "radio/portable_radio.hpp"

#include "core/log.hpp"
#include "core/text.hpp"

namespace gmm {

namespace {
// After entering/leaving a vehicle the game re-routes the radio; an "off" seen
// inside this window is the game switching emitters, not the player's choice.
constexpr double kTransitionGrace = 2.0;
// An "off" this soon after our own activation is the game reverting it. Kept
// short: a player opening the wheel and picking OFF takes longer than this, and
// a real revert by the game happens within a few frames.
constexpr double kRevertWindow = 1.5;
} // namespace

const char* PortableRadio::to_string(Status s) noexcept
{
    switch (s) {
    case Status::Disabled: return "disabled";
    case Status::Idle: return "idle";
    case Status::Active: return "active";
    case Status::Activating: return "activating";
    case Status::Ineffective: return "ineffective";
    case Status::Suspended: return "suspended";
    }
    return "?";
}

PortableRadio::PortableRadio(const Config& cfg)
    : enabled_(cfg.feature_portable_radio && cfg.portable_mode != PortableMode::Off),
      observe_only_(cfg.portable_activation == PortableActivation::ObserveOnly),
      respect_off_(cfg.respect_radio_off),
      suspend_in_cutscenes_(cfg.suspend_in_cutscenes),
      restore_on_unload_(cfg.restore_on_unload),
      retry_s_(cfg.activation_retry_ms / 1000.0),
      max_attempts_(cfg.activation_max_attempts)
{
    status_ = enabled_ ? Status::Idle : Status::Disabled;
}

void PortableRadio::set_status(Status s, const char* why)
{
    if (s == status_)
        return;
    GMM_LOGI("portable radio: %s -> %s (%s)", to_string(status_), to_string(s), why);
    status_ = s;
}

void PortableRadio::toggle_requested()
{
    pending_toggle_ = true;
}

void PortableRadio::handle_events(const RadioSnapshot& snap, const std::vector<RadioEvent>& events)
{
    for (const auto& e : events) {
        switch (e.type) {
        case RadioEventType::ExitedVehicle:
            // Continuity: the radio playing in the car keeps playing on foot.
            grace_until_ = snap.time + kTransitionGrace;
            attempts_ = 0;
            if (last_station_ != 0 && intent_.value_or(false))
                GMM_LOGI("portable radio: left vehicle with %s playing; keeping the radio on",
                         text::format_hex32(last_station_).c_str());
            break;
        case RadioEventType::EnteredVehicle:
            grace_until_ = snap.time + kTransitionGrace;
            attempts_ = 0;
            // The vehicle's own radio takes over. If we had switched the
            // player radio on, that is the game's business from here on.
            we_turned_on_ = false;
            break;
        case RadioEventType::RadioTurnedOn:
            if (!in_grace(snap.time) || snap.in_vehicle) {
                if (!intent_.value_or(false))
                    GMM_LOGI("portable radio: player turned the radio on");
                intent_ = true;
            }
            attempts_ = 0;
            break;
        case RadioEventType::RadioTurnedOff:
            if (held_off_)
                break;   // our own hold, not a choice
            if (snap.in_vehicle && !snap.vehicle_has_radio)
                break;   // a vehicle without a radio, not a choice
            if (in_grace(snap.time))
                break;
            if (snap.suspended())
                break;
            if (!snap.in_vehicle && snap.time - last_attempt_ < kRevertWindow) {
                // We switched it on moments ago and the game switched it back:
                // that is the game refusing, not the player choosing.
                GMM_LOGI("portable radio: the game switched the radio back off %.2fs after activation",
                         snap.time - last_attempt_);
                break;
            }
            if (respect_off_) {
                if (intent_.value_or(true))
                    GMM_LOGI("portable radio: radio switched off; respecting it");
                intent_ = false;
            }
            we_turned_on_ = false;
            break;
        case RadioEventType::StationChanged:
            if (e.to_station != 0)
                last_station_ = e.to_station;
            break;
        case RadioEventType::PlayerUnavailable:
            we_turned_on_ = false;
            break;
        default:
            break;
        }
    }
    if (snap.station_active()) {
        last_station_ = snap.station_hash;
        if (snap.in_vehicle && !in_grace(snap.time))
            intent_ = true;
    }
}

void PortableRadio::enforce(IGame& game, const RadioSnapshot& snap)
{
    if (snap.in_vehicle) {
        set_status(Status::Idle, "in a vehicle: the vehicle radio is in charge");
        return;
    }
    if (held_off_) {
        set_status(Status::Idle, "held off by the YouTube hotkey mode");
        return;
    }
    if (!intent_.value_or(false)) {
        set_status(Status::Idle, "player wants the radio off");
        return;
    }
    if (snap.radio_on) {
        if (status_ != Status::Active)
            GMM_LOGI("portable radio: on foot with station %s (index %d)",
                     text::format_hex32(snap.station_hash).c_str(), snap.station_index);
        set_status(Status::Active, "native radio playing on foot");
        attempts_ = 0;
        return;
    }
    if (observe_only_) {
        set_status(Status::Idle, "observe_only: not activating");
        return;
    }
    if (status_ == Status::Ineffective)
        return;
    if (snap.time < next_attempt_)
        return;
    if (attempts_ >= max_attempts_) {
        set_status(Status::Ineffective, "the game did not turn the player radio on");
        GMM_LOGW("portable radio: %d activation attempts had no effect. The game may gate the on-foot "
                 "radio behind its headphones item in this build; see docs/TESTING.md (send ghostys-music.log).",
                 attempts_);
        return;
    }
    ++attempts_;
    next_attempt_ = snap.time + retry_s_;
    last_attempt_ = snap.time;
    const bool ok = game.turn_player_radio_on(true);
    we_turned_on_ = true;
    GMM_LOGI("portable radio: AUDIO::_TURN_PLAYER_RADIO_ON(true) attempt %d/%d returned %s",
             attempts_, max_attempts_, ok ? "true" : "false");
    set_status(Status::Activating, "waiting for the game");
}

void PortableRadio::update(IGame& game, const RadioSnapshot& snap, const std::vector<RadioEvent>& events)
{
    if (!enabled_) {
        status_ = Status::Disabled;
        return;
    }
    if (!snap.player_valid) {
        set_status(Status::Idle, "no player");
        return;
    }
    handle_events(snap, events);

    if (pending_toggle_) {
        pending_toggle_ = false;
        const bool want = !(intent_.value_or(false) && (snap.radio_on || status_ == Status::Activating));
        intent_ = want;
        attempts_ = 0;
        if (status_ == Status::Ineffective)
            status_ = Status::Idle;
        GMM_LOGI("portable radio: toggle -> %s", want ? "on" : "off");
        if (!want && !snap.in_vehicle && snap.radio_on && !observe_only_) {
            game.turn_player_radio_off(true);
            we_turned_on_ = false;
        }
        next_attempt_ = 0.0;
    }

    for (const auto& e : events) {
        if (e.type == RadioEventType::ExitedVehicle || e.type == RadioEventType::Resumed) {
            if (status_ == Status::Ineffective)
                status_ = Status::Idle;   // a new situation deserves a new try
            attempts_ = 0;
            next_attempt_ = snap.time + 0.25;   // let the game finish its own transition first
        }
    }

    if (suspend_in_cutscenes_ && snap.suspended()) {
        set_status(Status::Suspended, snap.dead ? "player dead" : snap.cutscene ? "cutscene" : "screen faded");
        return;
    }
    if (status_ == Status::Suspended)
        status_ = Status::Idle;
    enforce(game, snap);
}

void PortableRadio::hold_native_off(IGame& game, const RadioSnapshot& snap, bool hold)
{
    if (hold == held_off_)
        return;
    held_off_ = hold;
    if (hold) {
        held_restore_ = snap.radio_on && !snap.in_vehicle;
        if (held_restore_ && !observe_only_)
            game.turn_player_radio_off(true);
    } else {
        // Whatever the hold switched off is switched back on, also when the
        // portable radio feature itself is disabled (the hold applies either way).
        if (held_restore_ && !snap.in_vehicle && !observe_only_)
            game.turn_player_radio_on(true);
        held_restore_ = false;
    }
}

void PortableRadio::shutdown(IGame& game, const RadioSnapshot& snap)
{
    if (restore_on_unload_ && we_turned_on_ && snap.player_valid && !snap.in_vehicle && snap.radio_on &&
        !observe_only_) {
        GMM_LOGI("portable radio: unloading; turning the on-foot radio back off");
        game.turn_player_radio_off(true);
    }
    we_turned_on_ = false;
}

} // namespace gmm
