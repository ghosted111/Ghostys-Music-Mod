// The companion Luau script (scripts/ghostys_music_station.luau) adds the
// YouTube station to the native radio wheel through VISE's game-UI radio API
// and records which wheel slot it got with vise.storage, which VISE saves as
// <scripts>/.data/<script>.json. This reads that file.
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace gmm {

// Flat JSON object -> key/value text (strings unquoted, numbers/bools as written).
// Nested objects/arrays are skipped. Returns nullopt on malformed input.
std::optional<std::map<std::string, std::string>> parse_flat_json_object(std::string_view json);

struct StationHandshake {
    enum class State { Missing, Pending, Ready, Failed };
    State state = State::Missing;
    std::uint32_t station_hash = 0;
    std::int32_t station_index = -1;
    std::string label;
    std::string reason;      // why Failed / Pending
    std::string nonce;       // changes on every script (re)load
};

StationHandshake parse_station_handshake(std::string_view json);
const char* to_string(StationHandshake::State s) noexcept;

} // namespace gmm
