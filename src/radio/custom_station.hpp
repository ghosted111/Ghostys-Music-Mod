// Our YouTube station's place on the native radio wheel, as reported by the
// Luau companion. Decides "is the player tuned to it right now".
#pragma once

#include "core/handshake.hpp"
#include "radio/radio_snapshot.hpp"

namespace gmm {

class CustomStationBinding {
public:
    void set_handshake(const StationHandshake& h);

    // Cross-checks the reported slot against the live registry (game thread,
    // call every few seconds). A slot that no longer holds our hash is dropped.
    void validate(const IGame& game);

    bool bound() const noexcept { return bound_; }
    bool is_selected(const RadioSnapshot& snap) const noexcept;
    std::uint32_t hash() const noexcept { return hs_.station_hash; }
    std::int32_t index() const noexcept { return hs_.station_index; }
    const StationHandshake& handshake() const noexcept { return hs_; }

private:
    StationHandshake hs_{};
    bool bound_ = false;
    bool validated_ = false;
};

} // namespace gmm
