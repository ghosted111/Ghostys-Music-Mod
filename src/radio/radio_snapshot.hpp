// One poll of the game's radio-related state.
#pragma once

#include "game/game_api.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace gmm {

struct RadioSnapshot {
    bool natives = false;          // VISE native bridge answered
    bool player_valid = false;
    EntityRef ped{};
    EntityRef vehicle{};
    bool in_vehicle = false;
    bool vehicle_has_radio = false;
    bool radio_on = false;         // AUDIO::_GET_LOCAL_PLAYER_RADIO_IS_ON
    bool retuning = false;
    std::uint32_t station_hash = 0;
    std::int32_t station_index = kRadioIndexOff;
    bool cutscene = false;
    bool faded_out = false;
    bool dead = false;
    double time = 0.0;             // seconds since the plugin started

    // A station is audible from the player's point of view.
    bool station_active() const noexcept
    {
        return radio_on && station_hash != 0 && station_hash != kRadioOffHash;
    }
    // Gameplay is in a state where the mod should not touch the radio.
    bool suspended() const noexcept { return !player_valid || dead || cutscene || faded_out; }
};

enum class RadioEventType {
    PlayerAvailable,
    PlayerUnavailable,
    EnteredVehicle,
    ExitedVehicle,
    RadioTurnedOn,
    RadioTurnedOff,
    StationChanged,
    Suspended,
    Resumed,
};

struct RadioEvent {
    RadioEventType type;
    std::uint32_t from_station = 0;
    std::uint32_t to_station = 0;
};

const char* to_string(RadioEventType t) noexcept;

} // namespace gmm
