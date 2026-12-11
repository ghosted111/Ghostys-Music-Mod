// Key and controller binding parsing (shared by every module that takes input).
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace gmm::input {

// XInput button bits (XINPUT_GAMEPAD_*).
namespace pad {
inline constexpr std::uint16_t kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008;
inline constexpr std::uint16_t kStart = 0x0010, kBack = 0x0020, kLS = 0x0040, kRS = 0x0080;
inline constexpr std::uint16_t kLB = 0x0100, kRB = 0x0200;
inline constexpr std::uint16_t kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000;
inline constexpr std::uint8_t kTriggerThreshold = 30;
} // namespace pad

struct PadCombo {
    std::uint16_t buttons = 0;
    bool left_trigger = false;
    bool right_trigger = false;
    bool empty() const noexcept { return buttons == 0 && !left_trigger && !right_trigger; }
};

// "F8", "END", "]", "A", "0x77" -> Windows virtual-key code.
std::optional<int> parse_key(std::string_view name);
// "RT+B", "LB+RIGHT" -> combo. Empty text -> empty combo (unbound); bad text -> nullopt.
std::optional<PadCombo> parse_pad_combo(std::string_view text);

} // namespace gmm::input
