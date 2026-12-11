// One shared configuration for every Ghostys Music Mod module (V1 now, V2/V3 later).
// File: plugins/ghostys-music/ghostys-music.ini
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace gmm {

class Ini;

enum class PortableMode {
    Off,        // never touch the player radio outside vehicles
    Auto,       // keep the player radio available outside vehicles, follow the player's own on/off choice
};

enum class PortableActivation {
    PlayerRadioNative,   // AUDIO::_TURN_PLAYER_RADIO_ON (documented VISE native)
    ObserveOnly,         // no game writes; log what the game does (research / safe mode)
};

enum class YoutubeActivation {
    Wheel,     // our station on the native radio wheel (needs the Luau companion script)
    Hotkey,    // toggle key plays the YouTube station over silence (fallback when the wheel slot is unavailable)
    Both,
};

struct Config {
    // [features]
    bool feature_portable_radio = true;
    bool feature_youtube_station = true;

    // [portable_radio]
    PortableMode portable_mode = PortableMode::Auto;
    PortableActivation portable_activation = PortableActivation::PlayerRadioNative;
    bool respect_radio_off = true;
    bool suspend_in_cutscenes = true;
    bool restore_on_unload = true;
    int activation_retry_ms = 1500;
    int activation_max_attempts = 4;

    // [youtube]
    YoutubeActivation youtube_activation = YoutubeActivation::Wheel;
    std::string playlists_file = "youtube.txt";
    bool shuffle = true;
    bool random_mix = true;
    bool continue_when_tuned_away = true;
    bool mute_game_radio_on_station = true;
    int youtube_volume = 100;              // 0..100
    bool auto_download_tools = true;
    bool auto_update_ytdlp = true;
    int cache_mb = 1024;
    std::string tools_dir = "tools";
    std::string cache_dir = "cache";

    // [audio]
    int master_volume = 100;               // 0..100, applies to every source this mod plays
    int volume_step = 5;
    bool pause_when_unfocused = false;
    int buffer_ms = 120;

    // [input]  (empty string = not bound)
    std::string key_next_track = "END";
    std::string key_prev_track = "HOME";
    std::string key_next_playlist = "PGDN";
    std::string key_prev_playlist = "PGUP";
    std::string key_volume_up = "]";
    std::string key_volume_down = "[";
    std::string key_youtube_toggle = "F8";
    std::string key_portable_toggle = "";
    std::string pad_next_track = "RT+B";
    std::string pad_prev_track = "RT+X";
    std::string pad_next_playlist = "";
    std::string pad_volume_up = "";
    std::string pad_volume_down = "";
    std::string pad_youtube_toggle = "";
    std::string pad_portable_toggle = "";

    // [handshake]
    std::string scripts_dir = "";          // empty: <game folder>/scripts
    std::string station_script = "ghostys_music_station";

    // [diagnostics]
    bool radio_probe = true;               // log every radio state change (cheap; needed for in-game verification)
    bool log_to_file = true;

    std::vector<std::string> warnings;     // filled by load()
};

Config load_config(const Ini& ini);
Config load_config_text(std::string_view text);

// The commented default file written on first start.
std::string default_config_text();

std::string_view to_string(PortableMode m) noexcept;
std::string_view to_string(PortableActivation a) noexcept;
std::string_view to_string(YoutubeActivation a) noexcept;

} // namespace gmm
