// Composition root: wires the modules a build has enabled. The plugin entry
// (src/plugin) and the tests both drive it through tick()/shutdown().
#pragma once

#include "audio/audio_arbiter.hpp"
#include "audio/mixer.hpp"
#include "core/config.hpp"
#include "core/handshake.hpp"
#include "game/diagnostics.hpp"
#include "game/game_api.hpp"
#include "input/input_router.hpp"
#include "platform/audio_output.hpp"
#include "platform/input_device.hpp"
#include "radio/custom_station.hpp"
#include "radio/portable_radio.hpp"
#include "radio/radio_observer.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace gmm {

class YtStation;

struct AppPaths {
    std::string plugins_dir;   // <game>/plugins
    std::string data_dir;      // <game>/plugins/ghostys-music
    std::string scripts_dir;   // <game>/scripts (VISE Luau)
};

// The game's own radio, as a source: when it has focus the mod renders nothing.
class NativeRadioSource final : public IPlaybackSource {
public:
    std::string_view id() const override { return "native_radio"; }
    SourceKind kind() const override { return SourceKind::NativeRadio; }
    SourceCaps caps() const override { return {}; }
    void on_focus_gained() override {}
    void on_focus_lost() override {}
    NowPlaying now_playing() const override { return {}; }
    PcmRing* pcm() override { return nullptr; }
    float gain() const override { return 0.0f; }
};

class App {
public:
    App(IGame& game, Config cfg, AppPaths paths, std::unique_ptr<platform::InputDevice> input,
        std::unique_ptr<platform::AudioOutput> audio);
    ~App();

    void start();
    void tick(double dt_seconds);
    void shutdown();

    // For tests and diagnostics.
    const PortableRadio& portable() const noexcept { return portable_; }
    const AudioArbiter& arbiter() const noexcept { return arbiter_; }
    const CustomStationBinding& binding() const noexcept { return binding_; }
    bool youtube_hotkey_on() const noexcept { return yt_hotkey_on_; }
    YtStation* youtube() noexcept { return yt_.get(); }
    Mixer& mixer() noexcept { return mixer_; }
    double time() const noexcept { return now_; }
    // Test hook: deliver a handshake as if the poller had read it.
    void inject_handshake(const StationHandshake& h);

private:
    void poll_radio();
    void decide_focus();
    void handle_actions(const std::vector<input::Action>& actions);
    void apply_vehicle_mute(bool want_mute);
    void handshake_loop();
    std::string handshake_path() const;

    IGame& game_;
    Config cfg_;
    AppPaths paths_;
    std::unique_ptr<platform::InputDevice> input_dev_;
    std::unique_ptr<platform::AudioOutput> audio_out_;

    input::InputRouter router_;
    RadioObserver observer_;
    RadioProbe probe_;
    PortableRadio portable_;
    CustomStationBinding binding_;
    AudioArbiter arbiter_;
    Mixer mixer_;
    NativeRadioSource native_radio_;
    std::unique_ptr<YtStation> yt_;

    RadioSnapshot snap_{};
    double now_ = 0.0;
    double next_poll_ = 0.0;
    double next_validate_ = 0.0;
    bool yt_hotkey_on_ = false;
    bool yt_wheel_enabled_ = false;
    bool yt_hotkey_enabled_ = false;
    EntityRef muted_vehicle_{};
    bool started_ = false;

    // Handshake poller (worker thread) -> game thread
    std::thread hs_thread_;
    std::atomic<bool> hs_running_{false};
    std::mutex hs_mu_;
    StationHandshake hs_latest_{};
    std::uint64_t hs_version_ = 0;
    std::uint64_t hs_applied_ = 0;
};

} // namespace gmm
