#include "app/app.hpp"

#include "core/log.hpp"
#include "core/text.hpp"
#include "platform/files.hpp"
#include "youtube/yt_station.hpp"

#include <chrono>

namespace gmm {

namespace {
constexpr double kPollInterval = 0.1;       // radio state, 10 Hz
constexpr double kValidateInterval = 3.0;   // wheel slot cross-check
} // namespace

App::App(IGame& game, Config cfg, AppPaths paths, std::unique_ptr<platform::InputDevice> input,
         std::unique_ptr<platform::AudioOutput> audio)
    : game_(game),
      cfg_(std::move(cfg)),
      paths_(std::move(paths)),
      input_dev_(std::move(input)),
      audio_out_(std::move(audio)),
      router_(cfg_),
      probe_(cfg_.radio_probe),
      portable_(cfg_),
      mixer_(arbiter_)
{
    arbiter_.add(&native_radio_);
    mixer_.set_master_volume(static_cast<float>(cfg_.master_volume) / 100.0f);

#if GMM_FEATURE_YOUTUBE_STATION
    if (cfg_.feature_youtube_station) {
        yt_wheel_enabled_ = cfg_.youtube_activation != YoutubeActivation::Hotkey;
        yt_hotkey_enabled_ = cfg_.youtube_activation != YoutubeActivation::Wheel;
        YtStation::Paths p;
        p.playlists_file = platform::is_absolute(cfg_.playlists_file) ? cfg_.playlists_file
                                                                       : platform::join(paths_.data_dir, cfg_.playlists_file);
        p.tools_dir = platform::is_absolute(cfg_.tools_dir) ? cfg_.tools_dir : platform::join(paths_.data_dir, cfg_.tools_dir);
        p.cache_dir = platform::is_absolute(cfg_.cache_dir) ? cfg_.cache_dir : platform::join(paths_.data_dir, cfg_.cache_dir);
        yt_ = std::make_unique<YtStation>(cfg_, std::move(p));
        arbiter_.add(yt_.get());
    }
#endif
}

App::~App()
{
    // shutdown() is the orderly path (game thread). This only stops threads.
    hs_running_.store(false);
    if (hs_thread_.joinable())
        hs_thread_.join();
    if (audio_out_)
        audio_out_->stop();
    if (yt_)
        yt_->stop();
}

void App::start()
{
    if (started_)
        return;
    started_ = true;
    for (const auto& w : cfg_.warnings)
        GMM_LOGW("config: %s", w.c_str());
    for (const auto& w : router_.warnings())
        GMM_LOGW("input: %s", w.c_str());
    GMM_LOGI("features: portable_radio=%d (%s, %s) youtube_station=%d (%s) phone_app=not-in-this-build",
             cfg_.feature_portable_radio && GMM_FEATURE_PORTABLE_RADIO, std::string(to_string(cfg_.portable_mode)).c_str(),
             std::string(to_string(cfg_.portable_activation)).c_str(), yt_ != nullptr,
             std::string(to_string(cfg_.youtube_activation)).c_str());

    if (yt_) {
        if (platform::file_exists(platform::join(paths_.plugins_dir, "gta6-custom-radio.asi")))
            GMM_LOGW("youtube station: gta6-custom-radio.asi (GTA6 Custom Radio / YT Playlist Radio) is also installed. "
                     "Both add a station to the wheel; only the one you tune to plays. Remove one to avoid two "
                     "copies of the same playlist on the wheel.");
        yt_->start();
        if (audio_out_ && !audio_out_->start(Mixer::kSampleRate, cfg_.buffer_ms,
                                             [this](std::int16_t* out, std::size_t frames) { mixer_.render(out, frames); }))
            GMM_LOGW("audio: could not open the default audio device; the YouTube station will be silent");

        if (yt_wheel_enabled_) {
            const std::string script = platform::join(paths_.scripts_dir, cfg_.station_script + ".luau");
            if (!platform::file_exists(script))
                GMM_LOGW("youtube station: %s is missing, so the station cannot be added to the radio wheel. "
                         "Copy scripts/%s.luau from the mod package, or set [youtube] activation=hotkey.",
                         script.c_str(), cfg_.station_script.c_str());
            hs_running_.store(true);
            hs_thread_ = std::thread([this] { handshake_loop(); });
        }
    }
}

std::string App::handshake_path() const
{
    return platform::join(platform::join(paths_.scripts_dir, ".data"), cfg_.station_script + ".json");
}

void App::handshake_loop()
{
    const std::string path = handshake_path();
    // Compared by content, not only mtime: the companion can write twice within
    // the file system's timestamp resolution (2 s on FAT/exFAT). The file is
    // tiny and read once a second. A file that never existed publishes nothing
    // (the initial state is already Missing); one that appears, changes or goes
    // away does.
    std::optional<std::string> last;
    // A "ready" file that is already there when the plugin starts was left by
    // an earlier session (the companion re-publishes on every load, and it can
    // only reach "ready" once the game UI is up, long after plugins load).
    // Trusting it could bind a stock station's slot, so it is ignored until the
    // file changes.
    last = platform::read_text_file(path, 64 * 1024);
    if (last) {
        if (parse_station_handshake(*last).state == StationHandshake::State::Ready)
            GMM_LOGI("youtube station: ignoring the wheel slot left from an earlier session; "
                     "waiting for the companion script");
        else
            last.reset();   // pending/failed are safe to show at once
    }
    while (hs_running_.load()) {
        auto txt = platform::read_text_file(path, 64 * 1024);
        // A failed read of a file that exists is a write in progress (VISE
        // replaces it by rename; Windows can refuse the open for a moment).
        const bool transient = !txt && platform::file_exists(path);
        if (!transient && txt != last) {
            last = std::move(txt);
            StationHandshake h;
            if (last)
                h = parse_station_handshake(*last);
            std::lock_guard<std::mutex> lk(hs_mu_);
            hs_latest_ = h;
            ++hs_version_;
        }
        for (int i = 0; i < 10 && hs_running_.load(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void App::inject_handshake(const StationHandshake& h)
{
    std::lock_guard<std::mutex> lk(hs_mu_);
    hs_latest_ = h;
    ++hs_version_;
}

void App::tick(double dt)
{
    if (!(dt > 0.0) || dt > 5.0)
        dt = 0.0;
    now_ += dt;
    mixer_.heartbeat(Mixer::steady_ms());

    if (input_dev_) {
        if (cfg_.pause_when_unfocused)
            mixer_.set_muted(!input_dev_->game_focused());
        const auto actions = router_.poll(*input_dev_);
        if (!actions.empty())
            handle_actions(actions);
    }

    {
        std::lock_guard<std::mutex> lk(hs_mu_);
        if (hs_version_ != hs_applied_) {
            hs_applied_ = hs_version_;
            binding_.set_handshake(hs_latest_);
            next_validate_ = 0.0;
        }
    }

    if (now_ >= next_poll_) {
        next_poll_ = now_ + kPollInterval;
        poll_radio();
    }
}

void App::poll_radio()
{
    snap_ = RadioObserver::read(game_, now_);
    const auto events = observer_.update(snap_);
    probe_.observe(game_, snap_, events);

#if GMM_FEATURE_PORTABLE_RADIO
    portable_.update(game_, snap_, events);
#endif

    if (binding_.bound() && snap_.player_valid && now_ >= next_validate_) {
        next_validate_ = now_ + kValidateInterval;
        binding_.validate(game_);
    }
    decide_focus();
}

void App::decide_focus()
{
    if (!snap_.player_valid) {
        arbiter_.release_all();
        apply_vehicle_mute(false);
        return;
    }
    const bool on_wheel = yt_ && yt_wheel_enabled_ && binding_.is_selected(snap_);
    const bool by_hotkey = yt_ && yt_hotkey_enabled_ && yt_hotkey_on_;
    // In a cutscene / dead / faded the YouTube station goes quiet like the game radio does.
    const bool want_yt = (on_wheel || by_hotkey) && !snap_.suspended();

#if GMM_FEATURE_PORTABLE_RADIO
    // Hotkey mode plays over silence: hold the native radio off on foot meanwhile.
    portable_.hold_native_off(game_, snap_, by_hotkey && !on_wheel && !snap_.in_vehicle);
#endif

    if (want_yt) {
        arbiter_.request_focus(yt_.get());
    } else if (snap_.station_active() && !on_wheel) {
        arbiter_.request_focus(&native_radio_);
    } else {
        arbiter_.release_all();
    }
    apply_vehicle_mute(want_yt && cfg_.mute_game_radio_on_station && snap_.in_vehicle);
}

void App::apply_vehicle_mute(bool want_mute)
{
    if (muted_vehicle_.valid() && (!want_mute || !(muted_vehicle_ == snap_.vehicle))) {
        game_.set_entity_radio_volume(muted_vehicle_, 1.0f);
        GMM_LOGI("audio: vehicle radio volume restored");
        muted_vehicle_ = {};
    }
    if (want_mute && !muted_vehicle_.valid() && snap_.vehicle.valid()) {
        const bool ok = game_.set_entity_radio_volume(snap_.vehicle, 0.0f);
        GMM_LOGI("audio: vehicle radio muted under the YouTube station (%s)", ok ? "ok" : "native returned false");
        muted_vehicle_ = snap_.vehicle;
    }
}

void App::handle_actions(const std::vector<input::Action>& actions)
{
    using input::Action;
    const bool yt_audible = yt_ && arbiter_.has_focus(yt_.get());
    for (const Action a : actions) {
        switch (a) {
        case Action::NextTrack:
            if (yt_audible)
                yt_->next_track();
            break;
        case Action::PreviousTrack:
            if (yt_audible)
                yt_->previous_track();
            break;
        case Action::NextPlaylist:
            if (yt_audible)
                yt_->next_collection();
            break;
        case Action::PreviousPlaylist:
            if (yt_audible)
                yt_->previous_collection();
            break;
        case Action::VolumeUp:
            if (yt_audible)
                yt_->change_volume(cfg_.volume_step);
            break;
        case Action::VolumeDown:
            if (yt_audible)
                yt_->change_volume(-cfg_.volume_step);
            break;
        case Action::YoutubeToggle:
            if (yt_ && yt_hotkey_enabled_) {
                yt_hotkey_on_ = !yt_hotkey_on_;
                GMM_LOGI("youtube station: hotkey %s", yt_hotkey_on_ ? "on" : "off");
            }
            break;
        case Action::PortableToggle:
            portable_.toggle_requested();
            break;
        case Action::Count:
            break;
        }
    }
}

void App::shutdown()
{
    GMM_LOGI("shutting down");
    hs_running_.store(false);
    if (hs_thread_.joinable())
        hs_thread_.join();
    arbiter_.release_all();
    apply_vehicle_mute(false);
#if GMM_FEATURE_PORTABLE_RADIO
    if (snap_.player_valid)
        portable_.hold_native_off(game_, snap_, false);
    portable_.shutdown(game_, snap_);
#endif
    if (audio_out_)
        audio_out_->stop();
    if (yt_)
        yt_->stop();
}

} // namespace gmm
