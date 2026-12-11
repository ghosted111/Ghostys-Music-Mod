#include "game/diagnostics.hpp"

#include "core/log.hpp"
#include "core/text.hpp"

#include <string>

namespace gmm {

void RadioProbe::observe(const IGame& game, const RadioSnapshot& s, const std::vector<RadioEvent>& events)
{
    if (!enabled_)
        return;
    if (!dumped_table_ && s.player_valid) {
        dumped_table_ = true;
        const std::int32_t n = game.unlocked_station_count();
        std::string line;
        for (std::int32_t i = 0; i < n && i < 64; ++i) {
            line += " ";
            line += std::to_string(i);
            line += "=";
            line += text::format_hex32(game.station_hash_at(i));
        }
        GMM_LOGI("probe: %d unlocked stations:%s", n, line.c_str());
    }
    for (const auto& e : events)
        GMM_LOGI("probe: event %s%s%s%s", to_string(e.type),
                 e.type == RadioEventType::StationChanged ? " " : "",
                 e.type == RadioEventType::StationChanged ? (text::format_hex32(e.from_station) + " -> ").c_str() : "",
                 e.type == RadioEventType::StationChanged ? text::format_hex32(e.to_station).c_str() : "");

    const bool changed = !have_last_ || s.player_valid != last_.player_valid || s.in_vehicle != last_.in_vehicle ||
                         s.vehicle_has_radio != last_.vehicle_has_radio || s.radio_on != last_.radio_on ||
                         s.station_hash != last_.station_hash || s.station_index != last_.station_index ||
                         s.retuning != last_.retuning || s.cutscene != last_.cutscene ||
                         s.faded_out != last_.faded_out || s.dead != last_.dead;
    if (changed) {
        GMM_LOGI("probe: t=%.2f player=%d veh=%d veh_radio=%d radio_on=%d station=%s idx=%d retune=%d cut=%d fade=%d dead=%d",
                 s.time, s.player_valid, s.in_vehicle, s.vehicle_has_radio, s.radio_on,
                 text::format_hex32(s.station_hash).c_str(), s.station_index, s.retuning, s.cutscene, s.faded_out,
                 s.dead);
        last_ = s;
        have_last_ = true;
    }
}

} // namespace gmm
