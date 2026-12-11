#include "youtube/yt_station.hpp"

#include "core/log.hpp"
#include "core/text.hpp"
#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/tool_installer.hpp"
#include "youtube/playlist_file.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <random>

namespace gmm {

namespace {

constexpr int kSampleRate = 48000;
constexpr const char* kAudioExts[] = {".m4a", ".webm", ".opus", ".mp4", ".mp3", ".ogg", ".aac"};

#if defined(_WIN32)
constexpr const char* kExe = ".exe";
#else
constexpr const char* kExe = "";
#endif

std::string last_nonempty_line(const std::string& s)
{
    std::string last;
    for (const auto& l : text::split(s, '\n')) {
        const auto t = text::trim(l);
        if (!t.empty())
            last = std::string(t);
    }
    return last;
}

} // namespace

const char* YtStation::to_string(Health h) noexcept
{
    switch (h) {
    case Health::Stopped: return "stopped";
    case Health::Starting: return "starting";
    case Health::NoPlaylists: return "no_playlists";
    case Health::ToolsMissing: return "tools_missing";
    case Health::Loading: return "loading";
    case Health::Ready: return "ready";
    case Health::Error: return "error";
    }
    return "?";
}

double YtStation::now_seconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

YtStation::YtStation(const Config& cfg, Paths paths)
    : shuffle_(cfg.shuffle),
      random_mix_(cfg.random_mix),
      continue_when_away_(cfg.continue_when_tuned_away),
      auto_download_(cfg.auto_download_tools),
      auto_update_(cfg.auto_update_ytdlp),
      cache_bytes_(static_cast<std::uint64_t>(cfg.cache_mb) * 1024u * 1024u),
      paths_(std::move(paths))
{
    volume_.store(cfg.youtube_volume, std::memory_order_relaxed);
}

YtStation::~YtStation()
{
    stop();
}

void YtStation::start()
{
    if (running_.exchange(true))
        return;
    stopping_.store(false);
    set_health(Health::Starting, "worker starting");
    worker_ = std::thread([this] { run(); });
}

void YtStation::stop()
{
    if (!running_.exchange(false)) {
        return;
    }
    // First: every child process and download the threads may be waiting on
    // watches this flag, so the joins below return promptly (game shutdown must
    // never wait for a playlist listing or a 200 MB tool download).
    stopping_.store(true);
    {
        std::lock_guard<std::mutex> lk(cv_mu_);
    }
    cv_.notify_all();
    cancel_downloads();
    if (worker_.joinable())
        worker_.join();
    if (refresher_.joinable())
        refresher_.join();
    stop_decoder();
    join_prefetch();
    set_health(Health::Stopped, "stopped");
}

void YtStation::set_health(Health h, const char* why)
{
    const Health prev = health_.exchange(h, std::memory_order_acq_rel);
    if (prev != h)
        GMM_LOGI("youtube station: %s (%s)", to_string(h), why);
}

void YtStation::on_focus_gained()
{
    want_play_.store(true, std::memory_order_release);
    cv_.notify_all();
}

void YtStation::on_focus_lost()
{
    want_play_.store(false, std::memory_order_release);
    cancel_downloads();
    cv_.notify_all();
}

void YtStation::next_track()
{
    pending_track_delta_.fetch_add(1);
    cancel_downloads();
    cv_.notify_all();
}

void YtStation::previous_track()
{
    pending_track_delta_.fetch_sub(1);
    cancel_downloads();
    cv_.notify_all();
}

void YtStation::next_collection()
{
    pending_source_delta_.fetch_add(1);
    cancel_downloads();
    cv_.notify_all();
}

void YtStation::previous_collection()
{
    pending_source_delta_.fetch_sub(1);
    cancel_downloads();
    cv_.notify_all();
}

void YtStation::change_volume(int delta)
{
    int v = volume_.load();
    v = std::clamp(v + delta, 0, 100);
    volume_.store(v);
    GMM_LOGI("youtube station: volume %d", v);
}

std::string YtStation::current_collection() const
{
    std::lock_guard<std::mutex> lk(state_mu_);
    if (current_ < sources_.size())
        return sources_[current_].name;
    return {};
}

NowPlaying YtStation::now_playing() const
{
    NowPlaying np;
    std::lock_guard<std::mutex> lk(state_mu_);
    if (current_ >= sources_.size())
        return np;
    Source& s = const_cast<Source&>(sources_[current_]);
    if (!s.loaded || s.order.empty() || !s.clock.started())
        return np;
    const auto pos = s.clock.at(now_seconds(), [&](std::size_t slot) { return slot_duration(s, slot); });
    np.track = s.catalog.tracks[s.order[pos.slot]];
    np.track.collection = s.is_mix ? s.name + " / " + np.track.collection : s.name;
    np.position = pos.offset;
    np.playing = want_play_.load(std::memory_order_acquire);
    return np;
}

// ---------------------------------------------------------------------------
// Worker
// ---------------------------------------------------------------------------

bool YtStation::ensure_tools()
{
    tools_.yt_dlp = platform::join(paths_.tools_dir, std::string("yt-dlp") + kExe);
    tools_.ffmpeg = platform::join(paths_.tools_dir, std::string("ffmpeg") + kExe);
    tools_.deno = platform::join(paths_.tools_dir, std::string("deno") + kExe);
    tools_.ffmpeg_dir = paths_.tools_dir;

    platform::create_dirs(paths_.tools_dir);
    const bool have_all = platform::file_exists(tools_.yt_dlp) && platform::file_exists(tools_.ffmpeg) &&
                          platform::file_exists(tools_.deno);
    if (!have_all) {
        if (!auto_download_) {
            GMM_LOGW("youtube station: yt-dlp, deno and ffmpeg are needed in %s (auto_download_tools=0)",
                     paths_.tools_dir.c_str());
            return false;
        }
        set_health(Health::Loading, "downloading playback tools (first start only)");
        if (!platform::file_exists(tools_.yt_dlp)) {
            GMM_LOGI("youtube station: downloading yt-dlp");
            if (!platform::download_file(std::string(yt::kYtDlpUrl), tools_.yt_dlp, &stopping_))
                return false;
        }
        if (!running_.load())
            return false;
        if (!platform::file_exists(tools_.deno)) {
            GMM_LOGI("youtube station: downloading deno (JavaScript runtime yt-dlp needs for YouTube)");
            const std::string zip = platform::join(paths_.tools_dir, "deno.zip");
            const bool ok = platform::download_file(std::string(yt::kDenoZipUrl), zip, &stopping_) &&
                            platform::extract_zip_member(zip, std::string("deno") + kExe, paths_.tools_dir, &stopping_);
            platform::remove_file(zip);
            if (!ok)
                return false;
        }
        if (!running_.load())
            return false;
        if (!platform::file_exists(tools_.ffmpeg)) {
            GMM_LOGI("youtube station: downloading ffmpeg (about 200 MB, once)");
            const std::string zip = platform::join(paths_.tools_dir, "ffmpeg.zip");
            const bool ok = platform::download_file(std::string(yt::kFfmpegZipUrl), zip, &stopping_) &&
                            platform::extract_zip_member(zip, std::string("ffmpeg") + kExe, paths_.tools_dir, &stopping_);
            platform::remove_file(zip);
            if (!ok)
                return false;
        }
    }
    if (!platform::file_exists(tools_.yt_dlp) || !platform::file_exists(tools_.ffmpeg))
        return false;
    if (!platform::file_exists(tools_.deno))
        tools_.deno.clear();
    return true;
}

void YtStation::load_sources()
{
    const auto text_opt = platform::read_text_file(paths_.playlists_file);
    if (!text_opt) {
        platform::write_text_file(paths_.playlists_file, default_playlist_file_text());
        GMM_LOGI("youtube station: created %s; add your playlist links there", paths_.playlists_file.c_str());
    }
    const PlaylistFile pf = parse_playlist_file(text_opt ? *text_opt : std::string());
    for (const auto& w : pf.warnings)
        GMM_LOGW("youtube station: %s: %s", paths_.playlists_file.c_str(), w.c_str());

    std::lock_guard<std::mutex> lk(state_mu_);
    sources_.clear();
    for (const auto& e : pf.entries) {
        Source s;
        s.name = e.name;
        s.url = e.url;
        sources_.push_back(std::move(s));
    }
    if (random_mix_ && sources_.size() >= 2) {
        Source mix;
        mix.name = "Random Mix";
        mix.is_mix = true;
        sources_.push_back(std::move(mix));
    }
    current_ = 0;
    GMM_LOGI("youtube station: %zu playlist(s) configured", pf.entries.size());
}

std::string YtStation::catalog_cache_path(const Source& s) const
{
    return platform::join(platform::join(paths_.cache_dir, "catalogs"), text::format_hex32(text::joaat(s.url)) + ".txt");
}

bool YtStation::load_catalog(std::size_t idx, bool allow_cache)
{
    std::string name, url, cache_path;
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (idx >= sources_.size() || sources_[idx].is_mix)
            return false;
        name = sources_[idx].name;
        url = sources_[idx].url;
        cache_path = catalog_cache_path(sources_[idx]);
    }

    yt::Catalog cat;
    bool from_cache = false;
    if (allow_cache) {
        if (const auto cached = platform::read_text_file(cache_path, 8u << 20)) {
            cat = yt::parse_catalog_cache(*cached, name);
            from_cache = !cat.tracks.empty();
        }
    }
    if (!from_cache) {
        std::string out;
        platform::ProcessSpec spec{tools_.yt_dlp, yt::list_playlist_args(tools_, url), paths_.tools_dir};
        const int rc = platform::run_capture(spec, 180000, out, 8u << 20, &stopping_);
        cat = yt::parse_print_output(out, name);
        if (cat.tracks.empty()) {
            GMM_LOGW("youtube station: \"%s\": no playable tracks (yt-dlp exit %d). Is the playlist public or unlisted?",
                     name.c_str(), rc);
            std::lock_guard<std::mutex> lk(state_mu_);
            if (idx < sources_.size())
                sources_[idx].failed = true;
            return false;
        }
        if (rc == -1) {
            // Cut short by the timeout: play what arrived, but do not cache a
            // partial list as if it were the whole playlist.
            GMM_LOGW("youtube station: \"%s\": listing timed out; using %zu tracks for now, not cached",
                     name.c_str(), cat.tracks.size());
        } else {
            platform::create_dirs(platform::parent_dir(cache_path));
            platform::write_text_file(cache_path, yt::serialize_catalog(cat));
        }
        GMM_LOGI("youtube station: \"%s\": %zu tracks (%zu unavailable skipped)", name.c_str(), cat.tracks.size(),
                 cat.skipped);
    } else {
        GMM_LOGI("youtube station: \"%s\": %zu tracks from the catalog cache", name.c_str(), cat.tracks.size());
    }

    std::lock_guard<std::mutex> lk(state_mu_);
    if (idx >= sources_.size())
        return false;
    Source& s = sources_[idx];
    const bool first = !s.loaded;
    // Keep the station "on air" across a catalog refresh: same track if it still exists.
    std::string playing_id;
    double playing_offset = 0.0;
    if (!first && s.clock.started() && !s.order.empty()) {
        const auto pos = s.clock.at(now_seconds(), [&](std::size_t slot) { return slot_duration(s, slot); });
        playing_id = s.catalog.tracks[s.order[pos.slot]].id;
        playing_offset = pos.offset;
    }
    s.catalog = std::move(cat);
    s.loaded = true;
    s.failed = false;
    if (!from_cache)
        s.refreshed = true;
    rebuild_order(s);
    std::size_t start_slot = 0;
    if (!playing_id.empty()) {
        for (std::size_t i = 0; i < s.order.size(); ++i)
            if (s.catalog.tracks[s.order[i]].id == playing_id)
                start_slot = i;
    } else if (!s.order.empty()) {
        // A station that "has been on air": start somewhere in its schedule.
        std::mt19937 rng(std::random_device{}());
        start_slot = std::uniform_int_distribution<std::size_t>(0, s.order.size() - 1)(rng);
        playing_offset = 0.0;
    }
    s.clock.start(s.order.size(), start_slot, now_seconds() - playing_offset);
    return true;
}

void YtStation::rebuild_order(Source& s)
{
    s.order.resize(s.catalog.tracks.size());
    for (std::size_t i = 0; i < s.order.size(); ++i)
        s.order[i] = i;
    if (shuffle_ || s.is_mix) {
        std::mt19937 rng(std::random_device{}());
        std::shuffle(s.order.begin(), s.order.end(), rng);
    }
}

void YtStation::build_mix()
{
    std::lock_guard<std::mutex> lk(state_mu_);
    Source* mix = nullptr;
    std::vector<const yt::Catalog*> parts;
    for (auto& s : sources_) {
        if (s.is_mix)
            mix = &s;
        else if (s.loaded)
            parts.push_back(&s.catalog);
    }
    if (!mix || mix->loaded || parts.empty())
        return;
    mix->catalog = yt::merge_unique(parts, mix->name);
    mix->loaded = true;
    rebuild_order(*mix);
    std::mt19937 rng(std::random_device{}());
    const std::size_t start = mix->order.empty() ? 0 : std::uniform_int_distribution<std::size_t>(0, mix->order.size() - 1)(rng);
    mix->clock.start(mix->order.size(), start, now_seconds());
    GMM_LOGI("youtube station: Random Mix ready (%zu tracks, duplicates dropped)", mix->catalog.tracks.size());
}

double YtStation::slot_duration(const Source& s, std::size_t slot) const
{
    if (slot >= s.order.size())
        return 0.0;
    return s.catalog.tracks[s.order[slot]].duration;
}

void YtStation::apply_pending_controls(double now)
{
    const int src_delta = pending_source_delta_.exchange(0);
    const int trk_delta = pending_track_delta_.exchange(0);
    if (src_delta == 0 && trk_delta == 0)
        return;
    std::lock_guard<std::mutex> lk(state_mu_);
    if (sources_.empty())
        return;
    if (src_delta != 0) {
        const auto n = static_cast<long long>(sources_.size());
        long long c = static_cast<long long>(current_) + src_delta;
        c = ((c % n) + n) % n;
        current_ = static_cast<std::size_t>(c);
        GMM_LOGI("youtube station: playlist \"%s\"", sources_[current_].name.c_str());
    }
    Source& s = sources_[current_];
    if (trk_delta != 0 && s.loaded && s.clock.started()) {
        auto dur = [&](std::size_t slot) { return slot_duration(s, slot); };
        for (int i = 0; i < trk_delta; ++i)
            s.clock.next(now);
        for (int i = 0; i > trk_delta; --i)
            s.clock.previous(now, dur);
    }
}

std::string YtStation::cached_file_for(const std::string& video_id) const
{
    for (const char* ext : kAudioExts) {
        const std::string p = platform::join(paths_.cache_dir, video_id + ext);
        if (platform::file_exists(p) && platform::file_size(p).value_or(0) > 1024)
            return p;
    }
    return {};
}

std::string YtStation::download(const std::string& video_id, std::shared_ptr<platform::ChildProcess>* slot)
{
    if (!yt::is_valid_video_id(video_id))
        return {};
    if (auto p = cached_file_for(video_id); !p.empty())
        return p;
    platform::create_dirs(paths_.cache_dir);
    const std::string tmpl = platform::join(paths_.cache_dir, "%(id)s.%(ext)s");
    platform::ProcessSpec spec{tools_.yt_dlp, yt::download_audio_args(tools_, video_id, tmpl), paths_.tools_dir};
    std::shared_ptr<platform::ChildProcess> proc = platform::spawn(spec);
    if (!proc)
        return {};
    {
        std::lock_guard<std::mutex> lk(dl_mu_);
        *slot = proc;
        // stop() may have run cancel_downloads() between spawn() and here.
        if (stopping_.load())
            proc->kill();
    }
    std::string out;
    char buf[4096];
    while (true) {
        const std::size_t n = proc->read(buf, sizeof(buf));
        if (n == 0)
            break;
        if (out.size() < (1u << 20))
            out.append(buf, n);
    }
    const int rc = proc->wait(30000);
    {
        std::lock_guard<std::mutex> lk(dl_mu_);
        slot->reset();
    }
    const std::string reported = last_nonempty_line(out);
    if (!reported.empty() && platform::file_exists(reported))
        return reported;
    if (auto p = cached_file_for(video_id); !p.empty())
        return p;
    if (running_.load())
        GMM_LOGW("youtube station: could not download %s (yt-dlp exit %d)", video_id.c_str(), rc);
    return {};
}

void YtStation::cancel_downloads()
{
    std::lock_guard<std::mutex> lk(dl_mu_);
    if (active_download_)
        active_download_->kill();
    if (stopping_.load() && prefetch_download_)
        prefetch_download_->kill();
}

void YtStation::start_prefetch(const std::string& video_id)
{
    if (!prefetch_done_.load() || video_id == prefetch_id_ || !cached_file_for(video_id).empty())
        return;
    join_prefetch();
    prefetch_id_ = video_id;
    prefetch_done_.store(false);
    prefetch_ = std::thread([this, video_id] {
        (void)download(video_id, &prefetch_download_);
        prefetch_done_.store(true);
    });
}

void YtStation::join_prefetch()
{
    {
        std::lock_guard<std::mutex> lk(dl_mu_);
        if (!running_.load() && prefetch_download_)
            prefetch_download_->kill();
    }
    if (prefetch_.joinable())
        prefetch_.join();
}

bool YtStation::start_decoder(const std::string& file, double offset, const TrackInfo& track, std::size_t source,
                              std::size_t slot)
{
    stop_decoder();
    platform::ProcessSpec spec{tools_.ffmpeg, yt::decode_args(file, offset, kSampleRate), paths_.tools_dir};
    std::shared_ptr<platform::ChildProcess> proc = platform::spawn(spec);
    if (!proc) {
        GMM_LOGW("youtube station: could not start ffmpeg");
        return false;
    }
    decoder_proc_ = proc;
    decoder_track_ = track.id;
    decoder_source_ = source;
    decoder_stop_.store(false);
    decoder_eof_.store(false);
    GMM_LOGI("youtube station: now playing \"%s\"%s%s [%s] at %.1fs (slot %zu)", track.title.c_str(),
             track.artist.empty() ? "" : " - ", track.artist.c_str(), track.id.c_str(), offset, slot);
    decoder_ = std::thread([this, proc] {
        std::vector<std::int16_t> buf(4096 * 2);
        std::size_t have_bytes = 0;
        auto* bytes = reinterpret_cast<unsigned char*>(buf.data());
        const std::size_t cap_bytes = buf.size() * sizeof(std::int16_t);
        while (!decoder_stop_.load(std::memory_order_acquire)) {
            const std::size_t n = proc->read(bytes + have_bytes, cap_bytes - have_bytes);
            if (n == 0)
                break;
            have_bytes += n;
            const std::size_t frames = have_bytes / 4;
            std::size_t written = 0;
            while (written < frames && !decoder_stop_.load(std::memory_order_acquire)) {
                written += ring_.write(buf.data() + written * 2, frames - written);
                if (written < frames)
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            const std::size_t used = frames * 4;
            std::memmove(bytes, bytes + used, have_bytes - used);
            have_bytes -= used;
        }
        decoder_eof_.store(true, std::memory_order_release);
    });
    return true;
}

void YtStation::stop_decoder()
{
    decoder_stop_.store(true, std::memory_order_release);
    if (decoder_proc_)
        decoder_proc_->kill();
    if (decoder_.joinable())
        decoder_.join();
    if (decoder_proc_)
        (void)decoder_proc_->wait(2000);
    decoder_proc_.reset();
    decoder_track_.clear();
    decoder_source_ = static_cast<std::size_t>(-1);
    decoder_eof_at_ = 0.0;
    ring_.clear();
}

void YtStation::evict_cache()
{
    if (cache_bytes_ == 0)
        return;
    auto files = platform::list_files(paths_.cache_dir);
    std::uint64_t total = 0;
    for (const auto& f : files)
        total += f.size;
    if (total <= cache_bytes_)
        return;
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.mtime < b.mtime; });
    for (const auto& f : files) {
        if (total <= cache_bytes_)
            break;
        if (!decoder_track_.empty() && f.path.find(decoder_track_) != std::string::npos)
            continue;
        if (!prefetch_id_.empty() && f.path.find(prefetch_id_) != std::string::npos)
            continue;
        if (platform::remove_file(f.path))
            total -= std::min(total, f.size);
    }
}

void YtStation::drive_playback(double now)
{
    const bool want = want_play_.load(std::memory_order_acquire);

    // Tuned away: stop making sound right away, keep the schedule.
    if (!want) {
        if (decoder_proc_)
            stop_decoder();
        if (was_playing_ && !continue_when_away_) {
            std::lock_guard<std::mutex> lk(state_mu_);
            if (current_ < sources_.size()) {
                Source& s = sources_[current_];
                (void)s.clock.at(now, [&](std::size_t slot) { return slot_duration(s, slot); });
                s.clock.pause(now);
            }
        }
        was_playing_ = false;
        return;
    }

    TrackInfo track, next_track;
    std::size_t slot = 0, src_idx = 0;
    double offset = 0.0;
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (current_ >= sources_.size())
            return;
        src_idx = current_;
        Source& s = sources_[current_];
        if (!was_playing_ && s.clock.paused())
            s.clock.resume(now);
        if (!s.loaded || s.order.empty())
            return;
        auto dur = [&](std::size_t sl) { return slot_duration(s, sl); };
        auto pos = s.clock.at(now, dur);
        // The decoder reached the end of the file but the schedule says the
        // track is still on (its listed length was too long): move on.
        if (decoder_eof_.load() && decoder_track_ == s.catalog.tracks[s.order[pos.slot]].id &&
            ring_.available() < 4800) {
            if (decoder_eof_at_ == 0.0)
                decoder_eof_at_ = now;
            else if (now - decoder_eof_at_ > 1.0) {
                s.clock.next(now);
                pos = s.clock.at(now, dur);
            }
        }
        slot = pos.slot;
        offset = pos.offset;
        track = s.catalog.tracks[s.order[slot]];
        next_track = s.catalog.tracks[s.order[(slot + 1) % s.order.size()]];
    }
    was_playing_ = true;

    if (decoder_proc_ && decoder_track_ == track.id && decoder_source_ == src_idx)
        return;   // already playing the right thing

    if (std::find(failed_ids_.begin(), failed_ids_.end(), track.id) != failed_ids_.end()) {
        std::lock_guard<std::mutex> lk(state_mu_);
        sources_[src_idx].clock.next(now);
        return;
    }

    if (prefetch_id_ == track.id && !prefetch_done_.load())
        join_prefetch();
    const std::string file = download(track.id, &active_download_);
    if (!running_.load() || !want_play_.load())
        return;
    if (file.empty()) {
        // Skipped (cancelled by the player, or unavailable): only remember real failures.
        if (pending_track_delta_.load() == 0 && pending_source_delta_.load() == 0) {
            failed_ids_.push_back(track.id);
            std::lock_guard<std::mutex> lk(state_mu_);
            sources_[src_idx].clock.next(now_seconds());
        }
        return;
    }
    // The download took time; join the broadcast where it is now.
    double join_offset = offset;
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (src_idx != current_)
            return;
        Source& s = sources_[src_idx];
        const auto pos = s.clock.at(now_seconds(), [&](std::size_t sl) { return slot_duration(s, sl); });
        if (s.catalog.tracks[s.order[pos.slot]].id != track.id)
            return;   // the song ended while downloading; the next loop picks the new one
        join_offset = pos.offset;
    }
    if (start_decoder(file, join_offset, track, src_idx, slot))
        set_health(Health::Ready, "playing");
    start_prefetch(next_track.id);
}

void YtStation::run()
{
    platform::create_dirs(paths_.cache_dir);
    load_sources();
    bool tools_ok = false;
    double next_tools_try = 0.0;
    bool updated = false;
    std::size_t lazy_next = 0;
    std::int64_t playlist_mtime = platform::file_mtime(paths_.playlists_file).value_or(0);
    double next_playlist_check = now_seconds() + 5.0;

    while (running_.load()) {
        {
            std::unique_lock<std::mutex> lk(cv_mu_);
            cv_.wait_for(lk, std::chrono::milliseconds(150));
        }
        if (!running_.load())
            break;
        const double now = now_seconds();

        // youtube.txt edited while the game runs: reload the list.
        if (now >= next_playlist_check) {
            next_playlist_check = now + 5.0;
            const auto mt = platform::file_mtime(paths_.playlists_file).value_or(0);
            if (mt != playlist_mtime) {
                playlist_mtime = mt;
                GMM_LOGI("youtube station: %s changed; reloading", paths_.playlists_file.c_str());
                stop_decoder();
                if (refresher_.joinable())
                    refresher_.join();
                refresher_started_ = false;
                load_sources();
                lazy_next = 0;
            }
        }

        bool empty;
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            empty = sources_.empty();
        }
        if (empty) {
            set_health(Health::NoPlaylists, "add Name=URL lines to youtube.txt");
            if (decoder_proc_)
                stop_decoder();
            continue;
        }

        if (!tools_ok) {
            if (now < next_tools_try)
                continue;
            tools_ok = ensure_tools();
            if (!tools_ok) {
                set_health(Health::ToolsMissing, "yt-dlp / ffmpeg unavailable; retrying in 2 minutes");
                next_tools_try = now + 120.0;
                continue;
            }
            if (auto_update_ && !updated) {
                updated = true;
                std::string out;
                platform::ProcessSpec spec{tools_.yt_dlp, yt::update_args(), paths_.tools_dir};
                const int rc = platform::run_capture(spec, 120000, out, 8u << 20, &stopping_);
                GMM_LOGI("youtube station: yt-dlp update check finished (exit %d)", rc);
            }
            set_health(Health::Loading, "loading playlists");
        }

        apply_pending_controls(now);

        // The playlist being listened to first; the rest one per pass.
        std::size_t cur;
        bool cur_loaded, cur_failed, cur_mix, cur_refreshed;
        std::size_t count;
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            count = sources_.size();
            cur = current_;
            cur_loaded = sources_[cur].loaded;
            cur_failed = sources_[cur].failed;
            cur_mix = sources_[cur].is_mix;
            cur_refreshed = sources_[cur].refreshed;
        }
        if (!cur_loaded && !cur_failed && !cur_mix) {
            load_catalog(cur, true);
            continue;
        }
        if (cur_failed && want_play_.load()) {
            // Nothing playable here: move on to the next playlist.
            std::lock_guard<std::mutex> lk(state_mu_);
            std::size_t tries = 0;
            do {
                current_ = (current_ + 1) % sources_.size();
            } while (sources_[current_].failed && ++tries < sources_.size());
            continue;
        }

        drive_playback(now);

        if (lazy_next < count) {
            bool need = false, mix = false;
            {
                std::lock_guard<std::mutex> lk(state_mu_);
                need = !sources_[lazy_next].loaded && !sources_[lazy_next].failed;
                mix = sources_[lazy_next].is_mix;
            }
            if (mix)
                build_mix();
            else if (need)
                load_catalog(lazy_next, true);
            ++lazy_next;
        } else if (!refresher_started_) {
            // Refresh every cached list once per session, on its own thread, so
            // songs added to a playlist show up without delaying playback.
            refresher_started_ = true;
            refresher_ = std::thread([this, count] {
                for (std::size_t i = 0; i < count && running_.load(); ++i) {
                    bool want = false;
                    {
                        std::lock_guard<std::mutex> lk(state_mu_);
                        want = i < sources_.size() && !sources_[i].is_mix && sources_[i].loaded && !sources_[i].refreshed;
                    }
                    if (want)
                        load_catalog(i, false);
                }
            });
        }
        (void)cur_refreshed;

        if (now - last_eviction_ > 60.0) {
            last_eviction_ = now;
            evict_cache();
        }
    }
    stop_decoder();
}

} // namespace gmm
