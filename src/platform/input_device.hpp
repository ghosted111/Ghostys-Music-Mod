// Raw keyboard and controller state. Bindings and edge detection live in src/input.
#pragma once

#include <cstdint>
#include <memory>

namespace gmm::platform {

struct PadState {
    bool connected = false;
    std::uint16_t buttons = 0;   // XINPUT_GAMEPAD_* bit layout
    std::uint8_t left_trigger = 0;
    std::uint8_t right_trigger = 0;
};

class InputDevice {
public:
    virtual ~InputDevice() = default;
    virtual bool key_down(int virtual_key) = 0;
    virtual PadState pad() = 0;
    // True while the game window has keyboard focus (keys are ignored otherwise).
    virtual bool game_focused() = 0;
};

std::unique_ptr<InputDevice> create_input_device();

} // namespace gmm::platform
