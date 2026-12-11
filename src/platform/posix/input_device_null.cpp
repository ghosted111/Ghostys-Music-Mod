#include "platform/input_device.hpp"

namespace gmm::platform {

namespace {
class NullInput final : public InputDevice {
public:
    bool key_down(int) override { return false; }
    PadState pad() override { return {}; }
    bool game_focused() override { return true; }
};
} // namespace

std::unique_ptr<InputDevice> create_input_device()
{
    return std::make_unique<NullInput>();
}

} // namespace gmm::platform
