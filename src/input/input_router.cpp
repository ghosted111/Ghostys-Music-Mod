#include "input/input_router.hpp"

namespace gmm::input {

const char* to_string(Action a) noexcept
{
    switch (a) {
    case Action::NextTrack: return "next_track";
    case Action::PreviousTrack: return "previous_track";
    case Action::NextPlaylist: return "next_playlist";
    case Action::PreviousPlaylist: return "previous_playlist";
    case Action::VolumeUp: return "volume_up";
    case Action::VolumeDown: return "volume_down";
    case Action::YoutubeToggle: return "youtube_toggle";
    case Action::PortableToggle: return "portable_toggle";
    case Action::Count: break;
    }
    return "?";
}

InputRouter::InputRouter(const Config& cfg)
{
    auto bind = [&](Action a, const std::string& key, const std::string& combo) {
        Binding& b = b_[static_cast<std::size_t>(a)];
        if (!key.empty()) {
            b.key = parse_key(key);
            if (!b.key)
                warnings_.push_back(std::string("key binding for ") + to_string(a) + " (\"" + key + "\") not understood");
        }
        if (const auto c = parse_pad_combo(combo))
            b.combo = *c;
        else
            warnings_.push_back(std::string("controller binding for ") + to_string(a) + " (\"" + combo + "\") not understood");
    };
    bind(Action::NextTrack, cfg.key_next_track, cfg.pad_next_track);
    bind(Action::PreviousTrack, cfg.key_prev_track, cfg.pad_prev_track);
    bind(Action::NextPlaylist, cfg.key_next_playlist, cfg.pad_next_playlist);
    bind(Action::PreviousPlaylist, cfg.key_prev_playlist, "");
    bind(Action::VolumeUp, cfg.key_volume_up, cfg.pad_volume_up);
    bind(Action::VolumeDown, cfg.key_volume_down, cfg.pad_volume_down);
    bind(Action::YoutubeToggle, cfg.key_youtube_toggle, cfg.pad_youtube_toggle);
    bind(Action::PortableToggle, cfg.key_portable_toggle, cfg.pad_portable_toggle);
}

std::vector<Action> InputRouter::poll(platform::InputDevice& dev)
{
    std::vector<Action> out;
    const bool focused = dev.game_focused();
    const platform::PadState ps = dev.pad();
    for (std::size_t i = 0; i < b_.size(); ++i) {
        Binding& b = b_[i];
        if (b.key) {
            const bool down = focused && dev.key_down(*b.key);
            if (down && !b.key_was)
                out.push_back(static_cast<Action>(i));
            b.key_was = down;
        }
        if (!b.combo.empty()) {
            bool down = ps.connected && focused && (ps.buttons & b.combo.buttons) == b.combo.buttons;
            if (b.combo.left_trigger)
                down = down && ps.left_trigger > pad::kTriggerThreshold;
            if (b.combo.right_trigger)
                down = down && ps.right_trigger > pad::kTriggerThreshold;
            if (down && !b.combo_was)
                out.push_back(static_cast<Action>(i));
            b.combo_was = down;
        }
    }
    return out;
}

} // namespace gmm::input
