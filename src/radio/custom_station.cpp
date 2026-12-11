#include "radio/custom_station.hpp"

#include "core/log.hpp"
#include "core/text.hpp"

namespace gmm {

void CustomStationBinding::set_handshake(const StationHandshake& h)
{
    const bool changed = h.state != hs_.state || h.station_hash != hs_.station_hash ||
                         h.station_index != hs_.station_index || h.nonce != hs_.nonce;
    hs_ = h;
    bound_ = h.state == StationHandshake::State::Ready;
    if (changed) {
        validated_ = false;
        if (bound_)
            GMM_LOGI("youtube station: wheel slot reported by the companion script: hash=%s index=%d label=\"%s\"",
                     text::format_hex32(h.station_hash).c_str(), h.station_index, h.label.c_str());
        else
            GMM_LOGI("youtube station: companion script state %s%s%s", to_string(h.state),
                     h.reason.empty() ? "" : ": ", h.reason.c_str());
    }
}

void CustomStationBinding::validate(const IGame& game)
{
    if (!bound_ || hs_.station_index < 0 || hs_.station_hash == 0)
        return;
    const std::int32_t unlocked = game.unlocked_station_count();
    if (hs_.station_index >= unlocked) {
        GMM_LOGW("youtube station: reported index %d is outside the %d unlocked stations", hs_.station_index, unlocked);
        bound_ = false;
        return;
    }
    const std::uint32_t live = game.station_hash_at(hs_.station_index);
    if (live != hs_.station_hash) {
        GMM_LOGW("youtube station: slot %d now holds %s, not our %s; waiting for the companion script",
                 hs_.station_index, text::format_hex32(live).c_str(), text::format_hex32(hs_.station_hash).c_str());
        bound_ = false;
        return;
    }
    if (!validated_) {
        validated_ = true;
        GMM_LOGI("youtube station: slot %d verified in the live station registry", hs_.station_index);
    }
}

bool CustomStationBinding::is_selected(const RadioSnapshot& snap) const noexcept
{
    if (!bound_ || !snap.radio_on)
        return false;
    if (hs_.station_hash != 0)
        return snap.station_hash == hs_.station_hash;
    return hs_.station_index >= 0 && snap.station_index == hs_.station_index;
}

} // namespace gmm
