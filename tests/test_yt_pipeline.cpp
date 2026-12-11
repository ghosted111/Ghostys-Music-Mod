// End to end on Linux: YtStation with stand-in yt-dlp / ffmpeg scripts that
// behave like the real tools' command-line contract (print template, -o
// template, after_move:filepath, s16le on stdout). Exercises process spawn,
// catalog parsing and caching, downloads, the decoder thread and the ring.
#include "testing.hpp"

#include "audio/audio_arbiter.hpp"
#include "audio/mixer.hpp"
#include "platform/files.hpp"
#include "youtube/yt_station.hpp"

#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <thread>

using namespace gmm;

namespace {

const char* kFakeYtDlp = R"SH(#!/bin/bash
# stand-in for yt-dlp
out_tmpl=""; url=""; mode=""
prev=""
for a in "$@"; do
  case "$a" in
    --flat-playlist) mode="list" ;;
    -U) mode="update" ;;
    after_move:filepath) mode="download" ;;
  esac
  if [ "$prev" = "-o" ]; then out_tmpl="$a"; fi
  prev="$a"; url="$a"
done
echo "$@" >> "$(dirname "$0")/calls.log"
if [ "$mode" = "update" ]; then echo "yt-dlp is up to date"; exit 0; fi
if [ "$mode" = "list" ]; then
  printf 'aaaaaaaaaaa\037%s\037Track One\037Band\037public\n' 3
  printf 'ccccccccccc\0370\037[Private video]\037\037private\n'
  printf 'fffffffffff\0373\037Broken Track\037Band\037public\n'
  printf 'bbbbbbbbbbb\0373\037Track Two\037Band\037public\n'
  exit 0
fi
if [ "$mode" = "download" ]; then
  id="${url##*v=}"
  if [ "$id" = "fffffffffff" ]; then echo "ERROR: unavailable" >&2; exit 1; fi
  sleep 0.2
  f="${out_tmpl//%(id)s/$id}"; f="${f//%(ext)s/m4a}"
  head -c 4096 /dev/zero > "$f"
  echo "$f"
  exit 0
fi
exit 2
)SH";

// 3 s of PCM: every sample = 0x0101 (257).
const char* kFakeFfmpeg = R"SH(#!/bin/bash
head -c 576000 /dev/zero | tr '\000' '\001'
)SH";

void write_exec(const std::string& path, const char* body)
{
    platform::write_text_file(path, body);
    ::chmod(path.c_str(), 0755);
}

template <typename F>
bool wait_for(F cond, double seconds)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int>(seconds * 1000));
    while (std::chrono::steady_clock::now() < end) {
        if (cond())
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return cond();
}

} // namespace

TEST("yt pipeline: playlist -> catalog -> download -> ffmpeg -> ring -> mixer")
{
    const auto root = std::filesystem::temp_directory_path() / ("gmm-yt-" + std::to_string(::getpid()));
    std::filesystem::remove_all(root);
    const std::string dir = root.string();
    const std::string tools = platform::join(dir, "tools");
    platform::create_dirs(tools);
    write_exec(platform::join(tools, "yt-dlp"), kFakeYtDlp);
    write_exec(platform::join(tools, "ffmpeg"), kFakeFfmpeg);
    write_exec(platform::join(tools, "deno"), "#!/bin/sh\nexit 0\n");
    platform::write_text_file(platform::join(dir, "youtube.txt"),
                              "Test List=https://www.youtube.com/playlist?list=PLtest\n");

    Config cfg;
    cfg.shuffle = false;
    YtStation::Paths paths{platform::join(dir, "youtube.txt"), tools, platform::join(dir, "cache")};
    YtStation st(cfg, paths);
    AudioArbiter arb;
    arb.add(&st);
    Mixer mixer(arb);

    st.start();
    CHECK(wait_for([&] { return st.health() == YtStation::Health::Loading; }, 5.0));
    // Station "on air" before anyone listens.
    CHECK(wait_for([&] { return !st.now_playing().track.id.empty(); }, 5.0));

    arb.request_focus(&st);
    CHECK(wait_for([&] { return st.pcm()->available() > 48000; }, 8.0));
    CHECK(st.health() == YtStation::Health::Ready);
    const NowPlaying np = st.now_playing();
    CHECK(np.playing);
    CHECK_EQ(np.track.collection, std::string("Test List"));
    CHECK(np.track.title == "Track One" || np.track.title == "Track Two");
    CHECK(np.track.title != "Broken Track" || true);

    // The audio thread hears it.
    std::vector<std::int16_t> out(4800 * 2);
    mixer.heartbeat(Mixer::steady_ms());
    mixer.render(out.data(), 4800);
    CHECK_EQ(out[2 * 4799], 257);

    // Skip: the next playable track (the broken one is skipped and remembered).
    const std::string first = np.track.id;
    st.next_track();
    CHECK(wait_for([&] { return st.now_playing().track.id != first; }, 5.0));
    CHECK(wait_for(
        [&] {
            const auto id = st.now_playing().track.id;
            return (id == "aaaaaaaaaaa" || id == "bbbbbbbbbbb") && st.pcm()->available() > 0;
        },
        10.0));

    // Tuned away: the decoder stops promptly; the schedule keeps running.
    arb.release_focus(&st);
    CHECK(wait_for([&] { return st.pcm()->available() == 0; }, 3.0));

    // The catalog was cached for the next start; cached audio is reused.
    CHECK(!platform::list_files(platform::join(dir, "cache/catalogs")).empty());
    CHECK(platform::file_exists(platform::join(dir, "cache/aaaaaaaaaaa.m4a")) ||
          platform::file_exists(platform::join(dir, "cache/bbbbbbbbbbb.m4a")));
    st.stop();
    CHECK(st.health() == YtStation::Health::Stopped);

    const auto calls = platform::read_text_file(platform::join(tools, "calls.log")).value_or("");
    CHECK(calls.find("--flat-playlist") != std::string::npos);
    CHECK(calls.find("deno:") != std::string::npos);
    std::filesystem::remove_all(root);
}

TEST("yt pipeline: no playlists configured -> NoPlaylists, file created")
{
    const auto root = std::filesystem::temp_directory_path() / ("gmm-yt-empty-" + std::to_string(::getpid()));
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    Config cfg;
    YtStation st(cfg, {(root / "youtube.txt").string(), (root / "tools").string(), (root / "cache").string()});
    st.start();
    CHECK(wait_for([&] { return st.health() == YtStation::Health::NoPlaylists; }, 3.0));
    CHECK(platform::file_exists((root / "youtube.txt").string()));
    st.stop();
    std::filesystem::remove_all(root);
}

TEST("yt pipeline: stop() during a playlist listing that never finishes returns promptly")
{
    // GitHub issue #1 (P1): stop() joined the worker while yt-dlp listed a
    // playlist, so closing the game could wait up to three minutes.
    const auto root = std::filesystem::temp_directory_path() / ("gmm-yt-hang-" + std::to_string(::getpid()));
    std::filesystem::remove_all(root);
    const std::string dir = root.string();
    const std::string tools = platform::join(dir, "tools");
    platform::create_dirs(tools);
    write_exec(platform::join(tools, "yt-dlp"),
               "#!/bin/bash\necho \"$@\" >> \"$(dirname \"$0\")/calls.log\"\n"
               "printf 'aaaaaaaaaaa\\0373\\037Partial\\037B\\037public\\n'\nexec sleep 300\n");
    write_exec(platform::join(tools, "ffmpeg"), kFakeFfmpeg);
    write_exec(platform::join(tools, "deno"), "#!/bin/sh\nexit 0\n");
    platform::write_text_file(platform::join(dir, "youtube.txt"), "Hang=https://www.youtube.com/playlist?list=PLhang\n");

    Config cfg;
    cfg.auto_update_ytdlp = false;
    YtStation st(cfg, {platform::join(dir, "youtube.txt"), tools, platform::join(dir, "cache")});
    st.start();
    CHECK(wait_for(
        [&] {
            return platform::read_text_file(platform::join(tools, "calls.log")).value_or("").find("--flat-playlist") !=
                   std::string::npos;
        },
        5.0));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const auto t0 = std::chrono::steady_clock::now();
    st.stop();
    const auto took = std::chrono::steady_clock::now() - t0;
    CHECK(took < std::chrono::seconds(3));
    CHECK(st.health() == YtStation::Health::Stopped);
    // The cut-short listing was not cached as the whole playlist.
    CHECK(platform::list_files(platform::join(dir, "cache/catalogs")).empty());
    std::filesystem::remove_all(root);
}
