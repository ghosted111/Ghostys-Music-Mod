#include "radio/radio_observer.hpp"

namespace gmm {

const char* to_string(RadioEventType t) noexcept
{
    switch (t) {
    case RadioEventType::PlayerAvailable: return "player_available";
    case RadioEventType::PlayerUnavailable: return "player_unavailable";
    case RadioEventType::EnteredVehicle: return "entered_vehicle";
    case RadioEventType::ExitedVehicle: return "exited_vehicle";
    case RadioEventType::RadioTurnedOn: return "radio_on";
    case RadioEventType::RadioTurnedOff: return "radio_off";
    case RadioEventType::StationChanged: return "station_changed";
    case RadioEventType::Suspended: return "suspended";
    case RadioEventType::Resumed: return "resumed";
    }
    return "?";
}

RadioSnapshot RadioObserver::read(const IGame& game, double now)
{
    RadioSnapshot s;
    s.time = now;
    s.natives = game.natives_ready();
    if (!s.natives)
        return s;
    s.ped = game.player_ped();
    s.player_valid = s.ped.valid();
    if (!s.player_valid)
        return s;
    s.dead = game.is_ped_dead_or_dying(s.ped);
    s.cutscene = game.is_cutscene_playing();
    s.faded_out = game.is_screen_faded_out();
    s.vehicle = game.vehicle_ped_is_using(s.ped);
    s.in_vehicle = s.vehicle.valid();
    s.vehicle_has_radio = s.in_vehicle && game.player_vehicle_has_radio();
    s.radio_on = game.local_player_radio_on();
    s.station_hash = game.player_station_hash();
    if (s.station_hash == kRadioOffHash)
        s.station_hash = 0;
    s.station_index = game.player_station_index();
    s.retuning = game.is_radio_retuning();
    return s;
}

std::vector<RadioEvent> RadioObserver::update(const RadioSnapshot& s)
{
    std::vector<RadioEvent> ev;
    if (!has_last_) {
        has_last_ = true;
        last_ = s;
        if (s.player_valid)
            ev.push_back({RadioEventType::PlayerAvailable});
        return ev;
    }
    const RadioSnapshot& p = last_;
    if (p.player_valid != s.player_valid)
        ev.push_back({s.player_valid ? RadioEventType::PlayerAvailable : RadioEventType::PlayerUnavailable});
    if (s.player_valid && p.player_valid) {
        if (!p.in_vehicle && s.in_vehicle)
            ev.push_back({RadioEventType::EnteredVehicle});
        else if (p.in_vehicle && !s.in_vehicle)
            ev.push_back({RadioEventType::ExitedVehicle});
        else if (p.in_vehicle && s.in_vehicle && !(p.vehicle == s.vehicle)) {
            ev.push_back({RadioEventType::ExitedVehicle});
            ev.push_back({RadioEventType::EnteredVehicle});
        }
        if (p.suspended() != s.suspended())
            ev.push_back({s.suspended() ? RadioEventType::Suspended : RadioEventType::Resumed});
        if (!p.radio_on && s.radio_on)
            ev.push_back({RadioEventType::RadioTurnedOn, p.station_hash, s.station_hash});
        else if (p.radio_on && !s.radio_on)
            ev.push_back({RadioEventType::RadioTurnedOff, p.station_hash, s.station_hash});
        if (p.station_hash != s.station_hash)
            ev.push_back({RadioEventType::StationChanged, p.station_hash, s.station_hash});
    }
    last_ = s;
    return ev;
}

} // namespace gmm
