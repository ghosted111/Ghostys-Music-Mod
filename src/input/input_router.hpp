// Turns raw keyboard/controller state into mod actions (rising edges only).
#pragma once

#include "core/config.hpp"
#include "input/bindings.hpp"
#include "platform/input_device.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace gmm::input {

enum class Action : std::uint8_t {
    NextTrack,
    PreviousTrack,
    NextPlaylist,
    PreviousPlaylist,
    VolumeUp,
    VolumeDown,
    YoutubeToggle,
    PortableToggle,
    Count
};

const char* to_string(Action a) noexcept;

class InputRouter {
public:
    explicit InputRouter(const Config& cfg);
    std::vector<Action> poll(platform::InputDevice& dev);
    // Bindings that failed to parse, for the log.
    const std::vector<std::string>& warnings() const noexcept { return warnings_; }

private:
    struct Binding {
        std::optional<int> key;
        PadCombo combo{};
        bool key_was = false;
        bool combo_was = false;
    };
    std::array<Binding, static_cast<std::size_t>(Action::Count)> b_{};
    std::vector<std::string> warnings_;
};

} // namespace gmm::input
