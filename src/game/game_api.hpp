// Everything the mod asks of the game, behind one interface.
//
// The real implementation (vise_game.cpp) calls only natives that VISE's
// binary-verified 1.0.2.1 profile documents (hash, argument cells, return
// type); see docs/RESEARCH-V1.md for the table. Tests use a scripted fake.
#pragma once

#include <cstdint>
#include <optional>

namespace gmm {

struct EntityRef {
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;
    bool valid() const noexcept { return lo != 0 || hi != 0; }
    bool operator==(const EntityRef&) const noexcept = default;
};

inline constexpr std::uint32_t kRadioOffHash = 0x077E9145u;   // joaat("OFF")
inline constexpr std::int32_t kRadioIndexOff = 255;

class IGame {
public:
    virtual ~IGame() = default;

    virtual bool natives_ready() const = 0;

    // Player / world state
    virtual EntityRef player_ped() const = 0;
    virtual EntityRef vehicle_ped_is_using(EntityRef ped) const = 0;
    virtual bool is_ped_dead_or_dying(EntityRef ped) const = 0;
    virtual bool is_cutscene_playing() const = 0;
    virtual bool is_screen_faded_out() const = 0;

    // Radio (AUDIO::)
    virtual bool player_vehicle_has_radio() const = 0;
    virtual bool local_player_radio_on() const = 0;
    virtual std::uint32_t player_station_hash() const = 0;   // 0 when off
    virtual std::int32_t player_station_index() const = 0;   // 255 when off
    virtual bool is_radio_retuning() const = 0;
    virtual std::int32_t unlocked_station_count() const = 0;
    virtual std::uint32_t station_hash_at(std::int32_t index) const = 0;

    virtual bool turn_player_radio_on(bool immediate) = 0;
    virtual bool turn_player_radio_off(bool immediate) = 0;
    virtual bool set_entity_radio_volume(EntityRef entity, float volume) = 0;
};

} // namespace gmm
