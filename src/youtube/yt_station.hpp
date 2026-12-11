// The YouTube playlist station: a CustomBroadcast source.
//
// Threads:
//   game thread   -> focus changes, skip/volume requests (atomics + condvar only)
//   worker thread -> tool setup, playlist catalogs, downloads, decoder control
//   decoder thread-> ffmpeg PCM -> PcmRing (lock-free) -> audio thread
// The game thread never waits for the network, a process or the disk here.
#pragma once

#include "audio/pcm_ring.hpp"
#include "audio/playback.hpp"
#include "core/config.hpp"
#include "youtube/broadcast_clock.hpp"
#include "youtube/yt_catalog.hpp"
#include "youtube/yt_commands.hpp"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace gmm {

namespace platform {
class ChildProcess;
}

class YtStation final : public IPlaybackSource {
public:
    struct Paths {
        std::string playlists_file;   // absolute
        std::string tools_dir;        // absolute
        std::string cache_dir;        // absolute
    };

    enum class Health { Stopped, Starting, NoPlaylists, ToolsMissing, Loading, Ready, Error };

    YtStation(const Config& cfg, Paths paths);
    ~YtStation() override;

    void start();
    void stop();

    // IPlaybackSource
    std::string_view id() const override { return "youtube_station"; }
    SourceKind kind() const override { return SourceKind::CustomBroadcast; }
    SourceCaps caps() const override { return SourceCaps{true, false, false, true}; }
    void on_focus_gained() override;
    void on_focus_lost() override;
    NowPlaying now_playing() const override;
    PcmRing* pcm() override { return &ring_; }
    float gain() const override { return static_cast<float>(volume_.load(std::memory_order_relaxed)) / 100.0f; }

    // Controls (any thread).
    void next_track();
    void previous_track();
    void next_collection();
    void previous_collection();
    void change_volume(int delta);
    int volume() const noexcept { return volume_.load(std::memory_order_relaxed); }

    Health health() const noexcept { return health_.load(std::memory_order_acquire); }
    static const char* to_string(Health h) noexcept;
    std::string current_collection() const;

private:
    struct Source {
        std::string name;
        std::string url;
        bool is_mix = false;
        yt::Catalog catalog;
        bool loaded = false;
        bool refreshed = false;
        bool failed = false;
        std::vector<std::size_t> order;
        BroadcastClock clock;
    };

    void run();
    void set_health(Health h, const char* why);
    bool ensure_tools();
    void load_sources();
    bool load_catalog(std::size_t idx, bool allow_cache);
    void build_mix();
    void rebuild_order(Source& s);
    double slot_duration(const Source& s, std::size_t slot) const;
    void apply_pending_controls(double now);
    void drive_playback(double now);
    std::string cached_file_for(const std::string& video_id) const;
    std::string download(const std::string& video_id, std::shared_ptr<platform::ChildProcess>* slot);
    void start_prefetch(const std::string& video_id);
    void join_prefetch();
    bool start_decoder(const std::string& file, double offset, const TrackInfo& track, std::size_t source,
                       std::size_t slot);
    void stop_decoder();
    void evict_cache();
    void cancel_downloads();
    std::string catalog_cache_path(const Source& s) const;

    static double now_seconds();

    // Settings
    const bool shuffle_;
    const bool random_mix_;
    const bool continue_when_away_;
    const bool auto_download_;
    const bool auto_update_;
    const std::uint64_t cache_bytes_;
    const Paths paths_;
    yt::ToolPaths tools_{};

    // Shared with the game thread
    std::atomic<bool> running_{false};
    std::atomic<bool> stopping_{false};   // set first in stop(); cancels child processes and downloads
    std::atomic<bool> want_play_{false};
    std::atomic<int> volume_{100};
    std::atomic<int> pending_track_delta_{0};
    std::atomic<int> pending_source_delta_{0};
    std::atomic<Health> health_{Health::Stopped};
    std::mutex cv_mu_;
    std::condition_variable cv_;

    // Worker state (guarded by state_mu_ where read by now_playing())
    mutable std::mutex state_mu_;
    std::vector<Source> sources_;
    std::size_t current_ = 0;
    bool was_playing_ = false;

    // Decoder
    PcmRing ring_{1u << 16};   // ~1.36 s at 48 kHz
    std::thread decoder_;
    std::atomic<bool> decoder_stop_{false};
    std::atomic<bool> decoder_eof_{false};
    std::shared_ptr<platform::ChildProcess> decoder_proc_;
    std::string decoder_track_;
    std::size_t decoder_source_ = static_cast<std::size_t>(-1);
    double decoder_eof_at_ = 0.0;

    // Downloads
    std::mutex dl_mu_;
    std::shared_ptr<platform::ChildProcess> active_download_;
    std::shared_ptr<platform::ChildProcess> prefetch_download_;
    std::thread prefetch_;
    std::string prefetch_id_;
    std::atomic<bool> prefetch_done_{true};
    std::vector<std::string> failed_ids_;

    std::thread worker_;
    std::thread refresher_;
    bool refresher_started_ = false;
    double last_eviction_ = 0.0;
};

} // namespace gmm
