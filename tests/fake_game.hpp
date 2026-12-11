// A scripted stand-in for the game. Models the radio the way V1 expects the
// real game to behave, plus knobs for the cases that can only be confirmed in
// game (e.g. "the game refuses the on-foot radio without headphones").
#pragma once

#include "game/game_api.hpp"

#include <vector>

namespace gmm::test {

class FakeGame : public IGame {
public:
    // World
    bool natives = true;
    bool has_player = true;
    bool in_vehicle = false;
    std::uint64_t vehicle_id = 0;
    bool vehicle_radio = true;
    bool dead = false, cutscene = false, faded = false;

    // Radio
    bool radio_on = false;
    std::uint32_t station = 0;
    std::int32_t station_idx = 255;
    std::vector<std::uint32_t> stations = {0x1111u, 0x2222u, 0x3333u};

    // Behaviour knobs
    bool on_foot_radio_allowed = true;   // false: the game ignores _TURN_PLAYER_RADIO_ON on foot
    bool revert_next_frame = false;      // true: it turns on, then the game switches it back off

    // Records
    int turn_on_calls = 0, turn_off_calls = 0;
    std::vector<std::pair<std::uint64_t, float>> volume_calls;

    void tune(std::uint32_t hash)
    {
        station = hash;
        radio_on = hash != 0;
        station_idx = 255;
        for (std::size_t i = 0; i < stations.size(); ++i)
            if (stations[i] == hash)
                station_idx = static_cast<std::int32_t>(i);
    }
    void enter_vehicle(std::uint64_t id) { in_vehicle = true; vehicle_id = id; }
    void exit_vehicle() { in_vehicle = false; vehicle_id = 0; }
    void frame()
    {
        if (pending_revert) {
            radio_on = false;
            pending_revert = false;
        }
    }

    bool natives_ready() const override { return natives; }
    EntityRef player_ped() const override { return has_player ? EntityRef{0x10, 0x20} : EntityRef{}; }
    EntityRef vehicle_ped_is_using(EntityRef) const override
    {
        return in_vehicle ? EntityRef{vehicle_id, 0x99} : EntityRef{};
    }
    bool is_ped_dead_or_dying(EntityRef) const override { return dead; }
    bool is_cutscene_playing() const override { return cutscene; }
    bool is_screen_faded_out() const override { return faded; }
    bool player_vehicle_has_radio() const override { return in_vehicle && vehicle_radio; }
    bool local_player_radio_on() const override { return radio_on; }
    std::uint32_t player_station_hash() const override { return radio_on ? station : 0; }
    std::int32_t player_station_index() const override { return radio_on ? station_idx : 255; }
    bool is_radio_retuning() const override { return false; }
    std::int32_t unlocked_station_count() const override { return static_cast<std::int32_t>(stations.size()); }
    std::uint32_t station_hash_at(std::int32_t i) const override
    {
        return i >= 0 && i < static_cast<std::int32_t>(stations.size()) ? stations[static_cast<std::size_t>(i)] : kRadioOffHash;
    }
    bool turn_player_radio_on(bool) override
    {
        ++turn_on_calls;
        if (!in_vehicle && !on_foot_radio_allowed)
            return false;
        radio_on = true;
        if (station == 0)
            station = stations.empty() ? 0 : stations[0];
        if (revert_next_frame)
            pending_revert = true;
        return true;
    }
    bool turn_player_radio_off(bool) override
    {
        ++turn_off_calls;
        radio_on = false;
        return true;
    }
    bool set_entity_radio_volume(EntityRef e, float v) override
    {
        volume_calls.emplace_back(e.lo, v);
        return true;
    }

private:
    bool pending_revert = false;
};

} // namespace gmm::test
