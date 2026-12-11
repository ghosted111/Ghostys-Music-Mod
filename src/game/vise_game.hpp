#pragma once

#include "game/game_api.hpp"

#include <vise.hpp>

namespace gmm {

class ViseGame final : public IGame {
public:
    explicit ViseGame(vise::Host host) noexcept : host_(host) {}

    bool natives_ready() const override;
    EntityRef player_ped() const override;
    EntityRef vehicle_ped_is_using(EntityRef ped) const override;
    bool is_ped_dead_or_dying(EntityRef ped) const override;
    bool is_cutscene_playing() const override;
    bool is_screen_faded_out() const override;

    bool player_vehicle_has_radio() const override;
    bool local_player_radio_on() const override;
    std::uint32_t player_station_hash() const override;
    std::int32_t player_station_index() const override;
    bool is_radio_retuning() const override;
    std::int32_t unlocked_station_count() const override;
    std::uint32_t station_hash_at(std::int32_t index) const override;

    bool turn_player_radio_on(bool immediate) override;
    bool turn_player_radio_off(bool immediate) override;
    bool set_entity_radio_volume(EntityRef entity, float volume) override;

private:
    vise::Host host_;
};

} // namespace gmm
