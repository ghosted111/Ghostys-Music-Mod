// Native calls. Every hash and argument layout below comes from the VISE SDK's
// vise_natives.hpp (generated from the 1.0.2.1 binary) and VISE's
// binary-verified ABI tables (docs/re-deep/explosions-radio-weapons-1.0.2.1.md,
// docs/re-shards/hud-ui-camera-1.0.2.1.md). Nothing here is guessed.
#include "game/vise_game.hpp"

#include <vise_game.hpp>
#include <vise_natives.hpp>

namespace gmm {

namespace N = vise::natives;

namespace {

vise::NativeHandle to_handle(EntityRef e) noexcept
{
    vise::NativeHandle h{};
    h.lo = e.lo;
    h.hi = e.hi;
    return h;
}

EntityRef from_handle(vise::NativeHandle h) noexcept
{
    return EntityRef{h.lo, h.hi};
}

} // namespace

bool ViseGame::natives_ready() const
{
    return vise::game::NativeInvoker(host_).ready();
}

EntityRef ViseGame::player_ped() const
{
    // PLAYER::PLAYER_PED_ID () -> Ped (16-byte handle)
    return from_handle(vise::game::NativeInvoker(host_).call<vise::NativeHandle>(N::PLAYER::PLAYER_PED_ID));
}

EntityRef ViseGame::vehicle_ped_is_using(EntityRef ped) const
{
    if (!ped.valid())
        return {};
    // PED::GET_VEHICLE_PED_IS_USING (Ped, BOOL includeLast) -> Vehicle
    return from_handle(vise::game::NativeInvoker(host_).call<vise::NativeHandle>(
        N::PED::GET_VEHICLE_PED_IS_USING, to_handle(ped), false));
}

bool ViseGame::is_ped_dead_or_dying(EntityRef ped) const
{
    if (!ped.valid())
        return true;
    // PED::IS_PED_DEAD_OR_DYING (Ped, BOOL) -> BOOL ; trailing bool ignored by the handler
    return vise::game::NativeInvoker(host_).call<bool>(N::PED::IS_PED_DEAD_OR_DYING, to_handle(ped), true);
}

bool ViseGame::is_cutscene_playing() const
{
    return vise::game::NativeInvoker(host_).call<bool>(N::ANIMSCENE::_IS_CUTSCENE_PLAYING);
}

bool ViseGame::is_screen_faded_out() const
{
    return vise::game::NativeInvoker(host_).call<bool>(N::CAMERA::IS_SCREEN_FADED_OUT);
}

bool ViseGame::player_vehicle_has_radio() const
{
    return vise::game::NativeInvoker(host_).call<bool>(N::AUDIO::DOES_PLAYER_VEH_HAVE_RADIO);
}

bool ViseGame::local_player_radio_on() const
{
    return vise::game::NativeInvoker(host_).call<bool>(N::AUDIO::_GET_LOCAL_PLAYER_RADIO_IS_ON);
}

std::uint32_t ViseGame::player_station_hash() const
{
    return vise::game::NativeInvoker(host_).call<std::uint32_t>(N::AUDIO::_GET_PLAYER_RADIO_STATION_HASH);
}

std::int32_t ViseGame::player_station_index() const
{
    const auto v = vise::game::NativeInvoker(host_).try_call<std::int32_t>(N::AUDIO::GET_PLAYER_RADIO_STATION_INDEX);
    return v ? *v : kRadioIndexOff;
}

bool ViseGame::is_radio_retuning() const
{
    return vise::game::NativeInvoker(host_).call<bool>(N::AUDIO::IS_RADIO_RETUNING);
}

std::int32_t ViseGame::unlocked_station_count() const
{
    return vise::game::NativeInvoker(host_).call<std::int32_t>(N::AUDIO::GET_NUM_UNLOCKED_RADIO_STATIONS);
}

std::uint32_t ViseGame::station_hash_at(std::int32_t index) const
{
    // Returns a u32 JOAAT hash in 1.0.2.1 (not a string as in GTA V); joaat("OFF") when invalid.
    return vise::game::NativeInvoker(host_).call<std::uint32_t>(N::AUDIO::GET_RADIO_STATION_NAME, index);
}

bool ViseGame::turn_player_radio_on(bool immediate)
{
    // AUDIO::_TURN_PLAYER_RADIO_ON (BOOL forceOrImmediate) -> BOOL
    const auto r = vise::game::NativeInvoker(host_).try_call<bool>(N::AUDIO::_TURN_PLAYER_RADIO_ON, immediate);
    return r.value_or(false);
}

bool ViseGame::turn_player_radio_off(bool immediate)
{
    // AUDIO::_TURN_PLAYER_RADIO_OFF (BOOL forceOrImmediate) -> void
    return vise::game::NativeInvoker(host_).invoke_void(N::AUDIO::_TURN_PLAYER_RADIO_OFF, immediate);
}

bool ViseGame::set_entity_radio_volume(EntityRef entity, float volume)
{
    if (!entity.valid())
        return false;
    // AUDIO::_SET_ENTITY_RADIO_VOLUME (Entity, f32 volume, BOOL) -> BOOL
    // The BOOL is passed as false: the override is owned like a script's.
    const auto r = vise::game::NativeInvoker(host_).try_call<bool>(N::AUDIO::_SET_ENTITY_RADIO_VOLUME,
                                                                    to_handle(entity), volume, false);
    return r.value_or(false);
}

} // namespace gmm
