#include "testing.hpp"

#include "audio/audio_arbiter.hpp"
#include "audio/mixer.hpp"
#include "audio/pcm_ring.hpp"

#include <thread>
#include <vector>

using namespace gmm;

TEST("pcm ring: wrap-around and capacity")
{
    PcmRing r(8);
    std::int16_t in[2 * 6], out[2 * 8];
    for (int i = 0; i < 12; ++i)
        in[i] = static_cast<std::int16_t>(i);
    CHECK_EQ(r.write(in, 6), std::size_t{6});
    CHECK_EQ(r.read(out, 4), std::size_t{4});
    CHECK_EQ(r.write(in, 6), std::size_t{6});   // wraps
    CHECK_EQ(r.write(in, 6), std::size_t{0});   // full
    CHECK_EQ(r.available(), std::size_t{8});
    CHECK_EQ(r.read(out, 8), std::size_t{8});
    CHECK_EQ(out[0], 8);    // frame 4 of the first write
    CHECK_EQ(out[4], 0);    // frame 0 of the second write
    CHECK_EQ(out[15], 11);
    r.write(in, 3);
    r.clear();
    CHECK_EQ(r.available(), std::size_t{0});
}

TEST("pcm ring: SPSC threads keep every frame in order")
{
    PcmRing r(1024);
    constexpr int kFrames = 200000;
    std::thread prod([&] {
        std::int16_t buf[2 * 97];
        int next = 0;
        while (next < kFrames) {
            int n = 0;
            for (; n < 97 && next + n < kFrames; ++n) {
                buf[n * 2] = static_cast<std::int16_t>((next + n) & 0x7FFF);
                buf[n * 2 + 1] = static_cast<std::int16_t>(~(next + n) & 0x7FFF);
            }
            std::size_t w = 0;
            while (w < static_cast<std::size_t>(n))
                w += r.write(buf + w * 2, static_cast<std::size_t>(n) - w);
            next += n;
        }
    });
    int expect = 0;
    bool ok = true;
    std::int16_t buf[2 * 61];
    while (expect < kFrames) {
        const std::size_t n = r.read(buf, 61);
        for (std::size_t i = 0; i < n; ++i, ++expect) {
            if (buf[i * 2] != static_cast<std::int16_t>(expect & 0x7FFF) ||
                buf[i * 2 + 1] != static_cast<std::int16_t>(~expect & 0x7FFF))
                ok = false;
        }
    }
    prod.join();
    CHECK(ok);
}

namespace {
struct FakeSource : IPlaybackSource {
    std::string name;
    SourceKind k;
    PcmRing ring{4096};
    bool has_ring = true;
    int gained = 0, lost = 0;
    float g = 1.0f;
    FakeSource(std::string n, SourceKind kind) : name(std::move(n)), k(kind) {}
    std::string_view id() const override { return name; }
    SourceKind kind() const override { return k; }
    SourceCaps caps() const override { return {}; }
    void on_focus_gained() override { ++gained; }
    void on_focus_lost() override { ++lost; }
    NowPlaying now_playing() const override { return {}; }
    PcmRing* pcm() override { return has_ring ? &ring : nullptr; }
    float gain() const override { return g; }
};
std::uint64_t g_fake_now = 1000;
std::uint64_t fake_clock() { return g_fake_now; }
} // namespace

TEST("arbiter: one audible source, last request wins, no auto-resume")
{
    AudioArbiter a;
    FakeSource radio("native", SourceKind::NativeRadio), yt("yt", SourceKind::CustomBroadcast),
        song("song", SourceKind::OnDemand);
    a.add(&radio);
    a.add(&yt);
    a.add(&song);
    a.request_focus(&yt);
    CHECK(a.has_focus(&yt));
    a.request_focus(&song);   // V3 rule: picking a song suspends the station
    CHECK(a.has_focus(&song));
    CHECK_EQ(yt.lost, 1);
    a.request_focus(&radio);  // picking a station suspends on-demand music
    CHECK_EQ(song.lost, 1);
    a.release_focus(&radio);
    CHECK(a.focused() == nullptr);   // nothing resumes by surprise
    CHECK_EQ(yt.gained, 1);
    a.request_focus(&yt);
    a.request_focus(&yt);            // idempotent
    CHECK_EQ(yt.gained, 2);
    FakeSource stranger("x", SourceKind::OnDemand);
    a.request_focus(&stranger);      // unknown sources are ignored
    CHECK(a.has_focus(&yt));
}

TEST("mixer: renders the focused ring with fades; silence without heartbeat")
{
    AudioArbiter a;
    FakeSource yt("yt", SourceKind::CustomBroadcast);
    a.add(&yt);
    Mixer m(a);
    m.set_clock(&fake_clock);
    std::vector<std::int16_t> pcm(4000 * 2, 10000), out(4000 * 2);

    // No focus: silence, ring untouched.
    yt.ring.write(pcm.data(), 4000);
    m.heartbeat(g_fake_now);
    m.render(out.data(), 1000);
    CHECK_EQ(out[1998], 0);
    CHECK_EQ(yt.ring.available(), std::size_t{4000});

    a.request_focus(&yt);
    m.render(out.data(), 2000);              // fade-in (15 ms = 720 frames), then full level
    CHECK(out[0] < 100);
    CHECK_EQ(out[2 * 1999], 10000);
    CHECK_EQ(yt.ring.available(), std::size_t{2000});

    g_fake_now += 1000;                      // the game stopped ticking (pause / loading)
    m.render(out.data(), 1000);
    CHECK(out[2 * 999] == 0);                // faded out
    const std::size_t left = yt.ring.available();
    m.render(out.data(), 1000);
    CHECK_EQ(yt.ring.available(), left);     // keeps its place while paused

    m.heartbeat(g_fake_now);
    yt.g = 0.5f;
    m.render(out.data(), 1000);
    CHECK_EQ(out[2 * 999], 2500);            // gain^2 curve: 0.5 -> 0.25
    m.set_master_volume(0.0f);
    m.render(out.data(), 1000);
    CHECK_EQ(out[2 * 999], 0);
}
