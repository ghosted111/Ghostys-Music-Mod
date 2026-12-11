#include "testing.hpp"

#include "app/app.hpp"
#include "fake_game.hpp"
#include "platform/files.hpp"
#include "youtube/yt_station.hpp"

#include <cstdlib>
#include <filesystem>

using namespace gmm;
using gmm::test::FakeGame;

namespace {

struct KeyInput : platform::InputDevice {
    int* held;
    explicit KeyInput(int* h) : held(h) {}
    bool key_down(int vk) override { return vk == *held; }
    platform::PadState pad() override { return {}; }
    bool game_focused() override { return true; }
};

std::string temp_dir(const char* tag)
{
    auto p = std::filesystem::temp_directory_path() / (std::string("gmm-test-") + tag + "-" + std::to_string(::getpid()));
    std::filesystem::remove_all(p);
    std::filesystem::create_directories(p);
    return p.string();
}

struct AppRig {
    FakeGame game;
    int held = -1;
    std::unique_ptr<App> app;
    std::string dir;
    AppRig(Config cfg, const char* tag)
    {
        dir = temp_dir(tag);
        AppPaths p{dir, platform::join(dir, "ghostys-music"), platform::join(dir, "scripts")};
        platform::create_dirs(p.data_dir);
        platform::create_dirs(p.scripts_dir);
        app = std::make_unique<App>(game, std::move(cfg), p, std::make_unique<KeyInput>(&held), nullptr);
        app->start();
    }
    ~AppRig()
    {
        app->shutdown();
        app.reset();
        std::filesystem::remove_all(dir);
    }
    void run(double s)
    {
        for (int i = 0; i < static_cast<int>(s * 60); ++i) {
            game.frame();
            app->tick(1.0 / 60.0);
        }
    }
    void press(int vk)
    {
        held = vk;
        run(0.05);
        held = -1;
        run(0.05);
    }
};

Config no_youtube()
{
    Config c;
    c.feature_youtube_station = false;
    return c;
}

StationHandshake ready(std::uint32_t hash, int index)
{
    StationHandshake h;
    h.state = StationHandshake::State::Ready;
    h.station_hash = hash;
    h.station_index = index;
    h.nonce = "1";
    return h;
}

} // namespace

TEST("app: portable toggle key drives the native player radio")
{
    Config c = no_youtube();
    c.key_portable_toggle = "F7";
    AppRig r(c, "toggle");
    r.run(0.5);
    CHECK(!r.game.radio_on);
    r.press(0x76);
    r.run(0.5);
    CHECK(r.game.radio_on);
    CHECK(r.app->arbiter().focused() != nullptr);
    CHECK_EQ(r.app->arbiter().focused()->kind(), SourceKind::NativeRadio);
    r.press(0x76);
    r.run(0.5);
    CHECK(!r.game.radio_on);
    CHECK(r.app->arbiter().focused() == nullptr);
}

TEST("app: YouTube wheel station gets focus anywhere and mutes the vehicle radio")
{
    Config c;
    c.auto_download_tools = false;
    AppRig r(c, "wheel");
    r.game.stations = {0x1111u, 0x2222u, 0x4C415251u};
    r.app->inject_handshake(ready(0x4C415251u, 2));
    r.run(0.5);
    CHECK(r.app->binding().bound());

    // In a vehicle, tuned to our station.
    r.game.enter_vehicle(5);
    r.game.tune(0x4C415251u);
    r.run(0.5);
    CHECK(r.app->arbiter().has_focus(r.app->youtube()));
    CHECK(!r.game.volume_calls.empty() && r.game.volume_calls.back().second == 0.0f);

    // Out of the vehicle: same station continues on foot, vehicle volume restored.
    r.game.exit_vehicle();
    r.run(2.5);   // past the vehicle-exit grace window
    CHECK(r.app->arbiter().has_focus(r.app->youtube()));
    CHECK(r.game.volume_calls.back().second == 1.0f);

    // Tune to a native station: YouTube suspended, native in charge.
    r.game.tune(0x2222u);
    r.run(0.5);
    CHECK_EQ(r.app->arbiter().focused()->kind(), SourceKind::NativeRadio);

    // Radio OFF: nothing audible from the mod.
    r.game.radio_on = false;
    r.run(0.5);
    CHECK(r.app->arbiter().focused() == nullptr);
}

TEST("app: a stale wheel slot is not mistaken for our station")
{
    Config c;
    c.auto_download_tools = false;
    AppRig r(c, "stale");
    r.game.stations = {0x1111u, 0x2222u, 0x3333u};   // our hash is not in the registry
    r.app->inject_handshake(ready(0x4C415251u, 2));
    r.run(4.0);
    CHECK(!r.app->binding().bound());
    r.game.tune(0x3333u);
    r.run(0.5);
    CHECK_EQ(r.app->arbiter().focused()->kind(), SourceKind::NativeRadio);
}

TEST("app: hotkey YouTube mode holds the on-foot native radio off, then restores it")
{
    Config c;
    c.auto_download_tools = false;
    c.youtube_activation = YoutubeActivation::Hotkey;
    AppRig r(c, "hotkey");
    r.game.tune(0x1111u);   // native radio already playing on foot
    r.run(0.5);
    r.press(0x77);          // F8
    r.run(0.5);
    CHECK(r.app->youtube_hotkey_on());
    CHECK(r.app->arbiter().has_focus(r.app->youtube()));
    CHECK(!r.game.radio_on);   // no overlapping audio
    r.press(0x77);
    r.run(0.5);
    CHECK(r.game.radio_on);    // the player's native radio is back
    CHECK_EQ(r.app->arbiter().focused()->kind(), SourceKind::NativeRadio);
}

TEST("app: cutscene silences the YouTube station like the game radio")
{
    Config c;
    c.auto_download_tools = false;
    AppRig r(c, "cutscene");
    r.game.stations = {0x1111u, 0x4C415251u};
    r.app->inject_handshake(ready(0x4C415251u, 1));
    r.game.tune(0x4C415251u);
    r.run(0.5);
    CHECK(r.app->arbiter().has_focus(r.app->youtube()));
    r.game.cutscene = true;
    r.run(0.5);
    CHECK(r.app->arbiter().focused() == nullptr);
    r.game.cutscene = false;
    r.run(0.5);
    CHECK(r.app->arbiter().has_focus(r.app->youtube()));
}
