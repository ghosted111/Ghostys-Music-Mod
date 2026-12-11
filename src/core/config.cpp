#include "core/config.hpp"

#include "core/ini.hpp"
#include "core/text.hpp"

namespace gmm {

namespace {

template <typename E, std::size_t N>
E parse_enum(const Ini& ini, std::string_view sec, std::string_view key, E fallback,
             const std::pair<std::string_view, E> (&names)[N], std::vector<std::string>& warnings)
{
    const auto v = ini.get(sec, key);
    if (!v)
        return fallback;
    for (const auto& [name, value] : names)
        if (text::iequals(text::trim(*v), name))
            return value;
    warnings.push_back("[" + std::string(sec) + "] " + std::string(key) + "=" + *v + " is not a known value; using the default");
    return fallback;
}

constexpr std::pair<std::string_view, PortableMode> kPortableModes[] = {
    {"off", PortableMode::Off}, {"auto", PortableMode::Auto}, {"on", PortableMode::Auto}};
constexpr std::pair<std::string_view, PortableActivation> kActivations[] = {
    {"player_radio_native", PortableActivation::PlayerRadioNative},
    {"observe_only", PortableActivation::ObserveOnly}};
constexpr std::pair<std::string_view, YoutubeActivation> kYtActivations[] = {
    {"wheel", YoutubeActivation::Wheel}, {"hotkey", YoutubeActivation::Hotkey}, {"both", YoutubeActivation::Both}};

} // namespace

Config load_config(const Ini& ini)
{
    Config c;
    c.warnings = ini.warnings();

    c.feature_portable_radio = ini.get_bool("features", "portable_radio", c.feature_portable_radio);
    c.feature_youtube_station = ini.get_bool("features", "youtube_station", c.feature_youtube_station);
    if (ini.has("features", "phone_app") && ini.get_bool("features", "phone_app", false))
        c.warnings.push_back("[features] phone_app is a V2 feature and is not part of this build; ignored");

    c.portable_mode = parse_enum(ini, "portable_radio", "mode", c.portable_mode, kPortableModes, c.warnings);
    c.portable_activation = parse_enum(ini, "portable_radio", "activation", c.portable_activation, kActivations, c.warnings);
    c.respect_radio_off = ini.get_bool("portable_radio", "respect_radio_off", c.respect_radio_off);
    c.suspend_in_cutscenes = ini.get_bool("portable_radio", "suspend_in_cutscenes", c.suspend_in_cutscenes);
    c.restore_on_unload = ini.get_bool("portable_radio", "restore_on_unload", c.restore_on_unload);
    c.activation_retry_ms = static_cast<int>(ini.get_int("portable_radio", "retry_interval_ms", c.activation_retry_ms, 250, 60000));
    c.activation_max_attempts = static_cast<int>(ini.get_int("portable_radio", "max_attempts", c.activation_max_attempts, 1, 50));

    c.youtube_activation = parse_enum(ini, "youtube", "activation", c.youtube_activation, kYtActivations, c.warnings);
    c.playlists_file = ini.get_string("youtube", "playlists_file", c.playlists_file);
    c.shuffle = ini.get_bool("youtube", "shuffle", c.shuffle);
    c.random_mix = ini.get_bool("youtube", "random_mix", c.random_mix);
    c.continue_when_tuned_away = ini.get_bool("youtube", "continue_when_tuned_away", c.continue_when_tuned_away);
    c.mute_game_radio_on_station = ini.get_bool("youtube", "mute_game_radio", c.mute_game_radio_on_station);
    c.youtube_volume = static_cast<int>(ini.get_int("youtube", "volume", c.youtube_volume, 0, 100));
    c.auto_download_tools = ini.get_bool("youtube", "auto_download_tools", c.auto_download_tools);
    c.auto_update_ytdlp = ini.get_bool("youtube", "auto_update_ytdlp", c.auto_update_ytdlp);
    c.cache_mb = static_cast<int>(ini.get_int("youtube", "cache_mb", c.cache_mb, 0, 1 << 20));
    c.tools_dir = ini.get_string("youtube", "tools_dir", c.tools_dir);
    c.cache_dir = ini.get_string("youtube", "cache_dir", c.cache_dir);

    c.master_volume = static_cast<int>(ini.get_int("audio", "master_volume", c.master_volume, 0, 100));
    c.volume_step = static_cast<int>(ini.get_int("audio", "volume_step", c.volume_step, 1, 50));
    c.pause_when_unfocused = ini.get_bool("audio", "pause_when_unfocused", c.pause_when_unfocused);
    c.buffer_ms = static_cast<int>(ini.get_int("audio", "buffer_ms", c.buffer_ms, 40, 1000));

    c.key_next_track = ini.get_string("input", "key_next_track", c.key_next_track);
    c.key_prev_track = ini.get_string("input", "key_prev_track", c.key_prev_track);
    c.key_next_playlist = ini.get_string("input", "key_next_playlist", c.key_next_playlist);
    c.key_prev_playlist = ini.get_string("input", "key_prev_playlist", c.key_prev_playlist);
    c.key_volume_up = ini.get_string("input", "key_volume_up", c.key_volume_up);
    c.key_volume_down = ini.get_string("input", "key_volume_down", c.key_volume_down);
    c.key_youtube_toggle = ini.get_string("input", "key_youtube_toggle", c.key_youtube_toggle);
    c.key_portable_toggle = ini.get_string("input", "key_portable_toggle", c.key_portable_toggle);
    c.pad_next_track = ini.get_string("input", "pad_next_track", c.pad_next_track);
    c.pad_prev_track = ini.get_string("input", "pad_prev_track", c.pad_prev_track);
    c.pad_next_playlist = ini.get_string("input", "pad_next_playlist", c.pad_next_playlist);
    c.pad_volume_up = ini.get_string("input", "pad_volume_up", c.pad_volume_up);
    c.pad_volume_down = ini.get_string("input", "pad_volume_down", c.pad_volume_down);
    c.pad_youtube_toggle = ini.get_string("input", "pad_youtube_toggle", c.pad_youtube_toggle);
    c.pad_portable_toggle = ini.get_string("input", "pad_portable_toggle", c.pad_portable_toggle);

    c.scripts_dir = ini.get_string("handshake", "scripts_dir", c.scripts_dir);
    c.station_script = ini.get_string("handshake", "station_script", c.station_script);

    c.radio_probe = ini.get_bool("diagnostics", "radio_probe", c.radio_probe);
    c.log_to_file = ini.get_bool("diagnostics", "log_to_file", c.log_to_file);
    return c;
}

Config load_config_text(std::string_view text)
{
    return load_config(Ini::parse(text));
}

std::string_view to_string(PortableMode m) noexcept
{
    return m == PortableMode::Off ? "off" : "auto";
}

std::string_view to_string(PortableActivation a) noexcept
{
    return a == PortableActivation::PlayerRadioNative ? "player_radio_native" : "observe_only";
}

std::string_view to_string(YoutubeActivation a) noexcept
{
    switch (a) {
    case YoutubeActivation::Wheel: return "wheel";
    case YoutubeActivation::Hotkey: return "hotkey";
    case YoutubeActivation::Both: return "both";
    }
    return "wheel";
}

std::string default_config_text()
{
    return R"INI(; ============================================================================
; Ghostys Music Mod - settings (one file for the whole mod)
; Lines starting with ; are comments. Restart the game after editing.
; ============================================================================

[features]
; V1: listen to the native radio outside vehicles, without buying headphones.
portable_radio=1
; V1: YouTube playlist station on the native radio wheel.
youtube_station=1

[portable_radio]
; auto = keep the native radio available on foot and follow your own on/off choice
; off  = never touch the radio outside vehicles
mode=auto
; player_radio_native = turn the game's own player radio on (AUDIO::_TURN_PLAYER_RADIO_ON)
; observe_only        = change nothing, only log what the game does (safe/research mode)
activation=player_radio_native
; 1 = if you switch the radio OFF on the wheel, the mod never switches it back on
respect_radio_off=1
; 1 = leave the radio alone during cutscenes and while the screen is faded out
suspend_in_cutscenes=1
; 1 = when the mod unloads, turn the on-foot radio back off if the mod turned it on
restore_on_unload=1
; how often to re-try when the game ignores the activation, and how many times
retry_interval_ms=1500
max_attempts=4

[youtube]
; wheel  = pick the station on the native radio wheel (needs scripts/ghostys_music_station.luau)
; hotkey = key_youtube_toggle switches the YouTube station on/off (fallback if the wheel slot is unavailable)
; both   = either way
activation=wheel
; playlist list (Name=URL per line), next to this file
playlists_file=youtube.txt
shuffle=1
; 1 = add a "Random Mix" source (every playlist shuffled together, duplicates dropped) when 2+ playlists exist
random_mix=1
; 1 = the station keeps "broadcasting" while you listen to something else (like a real station)
continue_when_tuned_away=1
; 1 = silence the vehicle's game radio while the YouTube station plays (prevents overlapping audio)
mute_game_radio=1
; 0-100
volume=100
; first start downloads yt-dlp, deno and ffmpeg from their official GitHub releases into tools/
auto_download_tools=1
auto_update_ytdlp=1
; songs are kept after their first play, up to this many MB (0 = no cache)
cache_mb=1024
tools_dir=tools
cache_dir=cache

[audio]
; 0-100, applies to everything this mod plays itself
master_volume=100
volume_step=5
pause_when_unfocused=0
; device buffer in milliseconds (higher = more robust, lower = snappier)
buffer_ms=120

[input]
; Keyboard: F1-F12, HOME, END, PGUP, PGDN, INSERT, DELETE, PAUSE, NUMPLUS, NUMMINUS,
; a letter or digit, [ ] - = , . / ; or a virtual-key code like 0x77. Empty = not bound.
key_next_track=END
key_prev_track=HOME
key_next_playlist=PGDN
key_prev_playlist=PGUP
key_volume_up=]
key_volume_down=[
key_youtube_toggle=F8
key_portable_toggle=
; Controller (XInput): A B X Y LB RB LT RT UP DOWN LEFT RIGHT BACK START LS RS joined with +
pad_next_track=RT+B
pad_prev_track=RT+X
pad_next_playlist=
pad_volume_up=
pad_volume_down=
pad_youtube_toggle=
pad_portable_toggle=

[handshake]
; where VISE keeps Luau scripts (empty = the "scripts" folder next to the game executable)
scripts_dir=
station_script=ghostys_music_station

[diagnostics]
; 1 = write every radio state change to ghostys-music.log (needed for in-game verification)
radio_probe=1
log_to_file=1
)INI";
}

} // namespace gmm
