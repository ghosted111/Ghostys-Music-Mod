#include "testing.hpp"

#include "youtube/broadcast_clock.hpp"
#include "youtube/playlist_file.hpp"
#include "youtube/yt_catalog.hpp"
#include "youtube/yt_commands.hpp"
#include "platform/process.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

using namespace gmm;

TEST("playlist file: YT Playlist Radio format is accepted unchanged")
{
    const auto pf = parse_playlist_file(
        "# YT Playlist Radio\n"
        "My Playlist=https://www.youtube.com/playlist?list=YOUR_PLAYLIST_ID\n"
        "Night Drive=https://www.youtube.com/playlist?list=PLabc123\n"
        "https://music.youtube.com/playlist?list=OLAK5uy_x\n"
        "Song=https://www.youtube.com/watch?v=dQw4w9WgXcQ\n"
        "Nope=https://example.com/playlist\n"
        "Night Drive 2=https://www.youtube.com/playlist?list=PLabc123\n");
    CHECK_EQ(pf.entries.size(), std::size_t{3});
    CHECK_EQ(pf.entries[0].name, std::string("Night Drive"));
    CHECK_EQ(pf.entries[0].url, std::string("https://www.youtube.com/playlist?list=PLabc123"));
    CHECK_EQ(pf.entries[1].name, std::string("Playlist 2"));
    CHECK(pf.entries[2].single_video);
    // not-youtube, single-video hint, duplicate
    CHECK_EQ(pf.warnings.size(), std::size_t{3});
}

TEST("playlist file: shipped default has no active entries")
{
    CHECK(parse_playlist_file(default_playlist_file_text()).entries.empty());
}

TEST("yt commands: video ids and arguments")
{
    CHECK(yt::is_valid_video_id("dQw4w9WgXcQ"));
    CHECK(!yt::is_valid_video_id("dQw4w9WgXc"));
    CHECK(!yt::is_valid_video_id("dQw4w9WgX;Q"));
    yt::ToolPaths t{"C:\\g\\tools\\yt-dlp.exe", "C:\\g\\tools\\ffmpeg.exe", "C:\\g\\tools\\deno.exe", "C:\\g\\tools"};
    const auto l = yt::list_playlist_args(t, "https://www.youtube.com/playlist?list=PLx");
    CHECK(std::find(l.begin(), l.end(), "--flat-playlist") != l.end());
    CHECK(std::find(l.begin(), l.end(), "deno:C:\\g\\tools\\deno.exe") != l.end());
    CHECK_EQ(l.back(), std::string("https://www.youtube.com/playlist?list=PLx"));
    const auto d = yt::download_audio_args(t, "dQw4w9WgXcQ", "C:\\c\\%(id)s.%(ext)s");
    CHECK_EQ(d.back(), std::string("https://www.youtube.com/watch?v=dQw4w9WgXcQ"));
    CHECK(std::find(d.begin(), d.end(), "after_move:filepath") != d.end());
    const auto f = yt::decode_args("C:\\c\\a.m4a", 12.5, 48000);
    CHECK(std::find(f.begin(), f.end(), "12.500") != f.end());
    CHECK_EQ(f.back(), std::string("pipe:1"));
    const auto z = yt::decode_args("x", 0.0, 48000);
    CHECK(std::find(z.begin(), z.end(), "-ss") == z.end());
}

TEST("process: Windows command-line quoting")
{
    CHECK_EQ(platform::quote_windows_arg("plain"), std::string("plain"));
    CHECK_EQ(platform::quote_windows_arg("C:\\Program Files\\x"), std::string("\"C:\\Program Files\\x\""));
    CHECK_EQ(platform::quote_windows_arg("a\"b"), std::string("\"a\\\"b\""));
    CHECK_EQ(platform::quote_windows_arg("end\\ "), std::string("\"end\\ \""));
    CHECK_EQ(platform::quote_windows_arg("tail\\"), std::string("tail\\"));
    CHECK_EQ(platform::quote_windows_arg("sp tail\\"), std::string("\"sp tail\\\\\""));
    CHECK_EQ(platform::quote_windows_arg(""), std::string("\"\""));
}

TEST("catalog: yt-dlp print output, unavailable entries, cache round trip, mix")
{
    const char S = yt::kFieldSep;
    std::string out;
    auto line = [&](const char* id, const char* dur, const char* title, const char* who, const char* avail) {
        out += std::string(id) + S + dur + S + title + S + who + S + avail + "\n";
    };
    line("aaaaaaaaaaa", "200", "Song A", "Artist A", "public");
    line("bbbbbbbbbbb", "NA", "Song B", "NA", "");
    line("ccccccccccc", "0", "[Private video]", "", "private");
    line("ddddddddddd", "180.5", "Song D", "D", "needs_auth");
    out += "ERROR: [youtube] xyz: Video unavailable\n";
    line("aaaaaaaaaaa", "200", "Song A again", "Artist A", "public");
    const auto c = yt::parse_print_output(out, "List");
    CHECK_EQ(c.tracks.size(), std::size_t{2});
    CHECK_EQ(c.skipped, std::size_t{2});
    CHECK_EQ(c.tracks[0].duration, 200.0);
    CHECK_EQ(c.tracks[1].duration, 0.0);
    CHECK(c.tracks[1].artist.empty());
    CHECK_EQ(c.tracks[0].collection, std::string("List"));
    const auto back = yt::parse_catalog_cache(yt::serialize_catalog(c), "List");
    CHECK_EQ(back.tracks.size(), std::size_t{2});
    CHECK_EQ(back.tracks[0].title, std::string("Song A"));

    yt::Catalog other;
    other.tracks.push_back({"bbbbbbbbbbb", "Song B", "", "Other", 0});
    other.tracks.push_back({"eeeeeeeeeee", "Song E", "", "Other", 0});
    const auto mix = yt::merge_unique({&c, &other}, "Random Mix");
    CHECK_EQ(mix.tracks.size(), std::size_t{3});
}

TEST("broadcast clock: live schedule keeps going while tuned away")
{
    BroadcastClock clk;
    const double d[] = {100, 50, 0 /* unknown -> 240 */};
    auto dur = [&](std::size_t s) { return d[s]; };
    clk.start(3, 0, 1000.0);
    auto p = clk.at(1010.0, dur);
    CHECK_EQ(p.slot, std::size_t{0});
    CHECK(p.offset > 9.99 && p.offset < 10.01);
    p = clk.at(1120.0, dur);   // 100 into slot0 done, 20 into slot1
    CHECK_EQ(p.slot, std::size_t{1});
    CHECK(p.offset > 19.99 && p.offset < 20.01);
    p = clk.at(1000.0 + 150 + 240 + 5, dur);   // wraps to slot 0
    CHECK_EQ(p.slot, std::size_t{0});
    CHECK(p.offset > 4.99 && p.offset < 5.01);
    // A week later: still bounded and consistent.
    p = clk.at(1000.0 + 7 * 86400.0, dur);
    CHECK(p.slot < 3);
    CHECK(p.offset >= 0 && p.offset < 240);
}

TEST("broadcast clock: next / previous / pause")
{
    BroadcastClock clk;
    auto dur = [](std::size_t) { return 100.0; };
    clk.start(4, 2, 0.0);
    clk.next(10.0);
    auto p = clk.at(10.0, dur);
    CHECK_EQ(p.slot, std::size_t{3});
    CHECK(p.offset < 0.001);
    clk.previous(30.0, dur);    // 20 s in: restart this track
    p = clk.at(30.0, dur);
    CHECK_EQ(p.slot, std::size_t{3});
    clk.previous(31.0, dur);    // 1 s in: go back one
    CHECK_EQ(clk.at(31.0, dur).slot, std::size_t{2});
    clk.next(40.0);
    CHECK_EQ(clk.at(40.0, dur).slot, std::size_t{3});
    clk.next(41.0);             // wraps
    CHECK_EQ(clk.at(41.0, dur).slot, std::size_t{0});
    (void)clk.at(51.0, dur);
    clk.pause(51.0);
    p = clk.at(500.0, dur);
    CHECK_EQ(p.slot, std::size_t{0});
    CHECK(p.offset > 9.99 && p.offset < 10.01);
    clk.resume(500.0);
    p = clk.at(505.0, dur);
    CHECK(p.offset > 14.99 && p.offset < 15.01);
}

TEST("playlist file: CRLF and a UTF-8 BOM")
{
    const auto f = parse_playlist_file("\xEF\xBB\xBF" "Chill=https://www.youtube.com/playlist?list=PLabc\r\n"
                                       "Rock = https://music.youtube.com/playlist?list=PLdef \r\n");
    CHECK_EQ(f.entries.size(), std::size_t{2});
    if (f.entries.size() == 2) {
        CHECK_EQ(f.entries[0].name, std::string("Chill"));
        CHECK_EQ(f.entries[1].url, std::string("https://music.youtube.com/playlist?list=PLdef"));
    }
}

TEST("catalog: yt-dlp output with Windows line endings")
{
    const std::string out = "dQw4w9WgXcQ\x1f" "213\x1f" "Song A\x1f" "Artist\x1f" "public\r\n"
                            "aaaaaaaaaaa\x1f" "0\x1f" "[Private video]\x1f" "\x1f" "needs_auth\r\n"
                            "bbbbbbbbbbb\x1f" "100\x1f" "Song B\x1f" "\x1f" "needs_auth\r\n"
                            "ERROR: something\r\n";
    const auto c = yt::parse_print_output(out, "P");
    CHECK_EQ(c.tracks.size(), std::size_t{1});
    CHECK_EQ(c.skipped, std::size_t{2});
    if (!c.tracks.empty()) {
        CHECK_EQ(c.tracks[0].id, std::string("dQw4w9WgXcQ"));
        CHECK_EQ(c.tracks[0].artist, std::string("Artist"));
    }
}

TEST("process: run_capture returns -1 when the timeout kills the child")
{
    std::string out;
    const auto t0 = std::chrono::steady_clock::now();
    const int rc = platform::run_capture(platform::ProcessSpec{"/bin/sh", {"-c", "echo partial; sleep 30"}, ""}, 300, out);
    CHECK_EQ(rc, -1);
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(10));
    CHECK_EQ(out, std::string("partial\n"));
    CHECK_EQ(platform::run_capture(platform::ProcessSpec{"/bin/sh", {"-c", "exit 3"}, ""}, 5000, out), 3);
}

TEST("process: run_capture stops at once when its cancel flag is set")
{
    std::atomic<bool> cancel{false};
    std::thread t([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        cancel.store(true);
    });
    std::string out;
    const auto t0 = std::chrono::steady_clock::now();
    const int rc = platform::run_capture(platform::ProcessSpec{"/bin/sh", {"-c", "sleep 30"}, ""}, 60000, out,
                                         1024, &cancel);
    t.join();
    CHECK_EQ(rc, -1);
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(5));
}
