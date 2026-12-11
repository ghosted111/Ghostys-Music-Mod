#include "testing.hpp"

#include "fake_game.hpp"
#include "radio/custom_station.hpp"
#include "radio/portable_radio.hpp"
#include "radio/radio_observer.hpp"

using namespace gmm;
using gmm::test::FakeGame;

namespace {

struct Rig {
    FakeGame game;
    Config cfg;
    PortableRadio pr;
    RadioObserver obs;
    double now = 0.0;
    explicit Rig(Config c = Config{}) : cfg(c), pr(cfg) {}
    // Advance in 100 ms polls, like the app does.
    void run(double seconds)
    {
        const int steps = static_cast<int>(seconds * 10.0 + 0.5);
        for (int i = 0; i < steps; ++i) {
            now += 0.1;
            game.frame();
            const auto snap = RadioObserver::read(game, now);
            const auto ev = obs.update(snap);
            pr.update(game, snap, ev);
        }
    }
};

} // namespace

TEST("portable: leaving a vehicle with the radio on keeps the native radio on foot")
{
    Rig r;
    r.game.enter_vehicle(7);
    r.game.tune(0x2222u);
    r.run(1.0);
    CHECK(r.pr.status() == PortableRadio::Status::Idle);   // the vehicle radio is in charge
    CHECK(r.pr.intent() == true);
    // The game drops the player radio as the player gets out.
    r.game.exit_vehicle();
    r.game.radio_on = false;
    r.run(1.0);
    CHECK(r.game.turn_on_calls >= 1);
    CHECK(r.game.radio_on);
    CHECK_EQ(r.game.player_station_hash(), 0x2222u);       // same station continues
    CHECK(r.pr.status() == PortableRadio::Status::Active);
    // Back in: no fight with the vehicle radio, no duplicate player.
    const int calls = r.game.turn_on_calls;
    r.game.enter_vehicle(8);
    r.run(1.0);
    CHECK_EQ(r.game.turn_on_calls, calls);
}

TEST("portable: radio switched OFF by the player is respected")
{
    Rig r;
    r.game.enter_vehicle(7);
    r.game.tune(0x1111u);
    r.run(0.5);
    r.game.exit_vehicle();
    r.game.radio_on = false;
    r.run(4.0);
    CHECK(r.game.radio_on);
    r.game.radio_on = false;   // player picks OFF on the wheel, on foot
    r.run(5.0);
    CHECK(!r.game.radio_on);
    CHECK(r.pr.intent() == false);
    const int calls = r.game.turn_on_calls;
    r.run(5.0);
    CHECK_EQ(r.game.turn_on_calls, calls);
    // And turning it OFF in the car means it stays off after getting out.
    r.game.enter_vehicle(9);
    r.game.tune(0x3333u);
    r.run(3.0);
    r.game.radio_on = false;
    r.run(3.0);
    r.game.exit_vehicle();
    r.run(3.0);
    CHECK(!r.game.radio_on);
}

TEST("portable: the game refusing the on-foot radio ends in Ineffective, bounded attempts")
{
    Config c;
    c.activation_max_attempts = 3;
    c.activation_retry_ms = 500;
    Rig r(c);
    r.game.on_foot_radio_allowed = false;
    r.game.enter_vehicle(7);
    r.game.tune(0x1111u);
    r.run(0.5);
    r.game.exit_vehicle();
    r.game.radio_on = false;
    r.run(10.0);
    CHECK_EQ(r.game.turn_on_calls, 3);
    CHECK(r.pr.status() == PortableRadio::Status::Ineffective);
    // A new situation (next vehicle exit) gets a fresh, bounded try.
    r.game.enter_vehicle(8);
    r.game.tune(0x1111u);
    r.run(3.0);
    r.game.exit_vehicle();
    r.game.radio_on = false;
    r.run(10.0);
    CHECK_EQ(r.game.turn_on_calls, 6);
}

TEST("portable: game reverting the activation is not taken as the player's OFF")
{
    Config c;
    c.activation_max_attempts = 3;
    c.activation_retry_ms = 500;
    Rig r(c);
    r.game.revert_next_frame = true;
    r.game.enter_vehicle(7);
    r.game.tune(0x1111u);
    r.run(0.5);
    r.game.exit_vehicle();
    r.game.radio_on = false;
    r.run(10.0);
    CHECK(r.pr.intent() == true);
    CHECK_EQ(r.game.turn_on_calls, 3);
    CHECK(r.pr.status() == PortableRadio::Status::Ineffective);
}

TEST("portable: toggle input turns the on-foot radio on and off")
{
    Rig r;
    r.run(0.5);
    CHECK(!r.game.radio_on);
    r.pr.toggle_requested();
    r.run(0.5);
    CHECK(r.game.radio_on);
    r.pr.toggle_requested();
    r.run(0.5);
    CHECK(!r.game.radio_on);
    CHECK(r.pr.intent() == false);
}

TEST("portable: hands off during cutscenes, death and fades")
{
    Rig r;
    r.pr.toggle_requested();
    r.run(0.5);
    CHECK(r.game.radio_on);
    r.game.cutscene = true;
    r.game.radio_on = false;   // the game silences the radio for the cutscene
    r.run(3.0);
    CHECK(r.pr.status() == PortableRadio::Status::Suspended);
    CHECK(!r.game.radio_on);
    r.game.cutscene = false;
    r.run(1.0);
    CHECK(r.game.radio_on);    // back after the cutscene
}

TEST("portable: observe_only and mode=off never write to the game")
{
    Config c;
    c.portable_activation = PortableActivation::ObserveOnly;
    Rig r(c);
    r.game.enter_vehicle(7);
    r.game.tune(0x1111u);
    r.run(0.5);
    r.game.exit_vehicle();
    r.game.radio_on = false;
    r.run(5.0);
    CHECK_EQ(r.game.turn_on_calls, 0);
    Config off;
    off.portable_mode = PortableMode::Off;
    Rig r2(off);
    r2.pr.toggle_requested();
    r2.run(2.0);
    CHECK_EQ(r2.game.turn_on_calls, 0);
    CHECK(r2.pr.status() == PortableRadio::Status::Disabled);
}

TEST("portable: the YouTube hotkey hold gives the radio back even with mode=off")
{
    // GitHub issue #1 (P2): the hold switched an on-foot station off, and with
    // the portable radio disabled the release never switched it back on.
    Config off;
    off.portable_mode = PortableMode::Off;
    Rig r(off);
    r.game.radio_on = true;   // playing on foot by the game's own means (e.g. headphones)
    r.game.tune(0x2222u);
    r.run(0.5);
    auto snap = RadioObserver::read(r.game, r.now);
    r.pr.hold_native_off(r.game, snap, true);
    CHECK(!r.game.radio_on);
    snap = RadioObserver::read(r.game, r.now);
    r.pr.hold_native_off(r.game, snap, false);
    CHECK(r.game.radio_on);
    // Nothing to give back if the radio was off when the hold began.
    r.game.radio_on = false;
    const int calls = r.game.turn_on_calls;
    snap = RadioObserver::read(r.game, r.now);
    r.pr.hold_native_off(r.game, snap, true);
    snap = RadioObserver::read(r.game, r.now);
    r.pr.hold_native_off(r.game, snap, false);
    CHECK_EQ(r.game.turn_on_calls, calls);
}

TEST("portable: unload restores only what the mod changed")
{
    Rig r;
    r.pr.toggle_requested();
    r.run(0.5);
    CHECK(r.pr.we_turned_it_on());
    r.pr.shutdown(r.game, RadioObserver::read(r.game, r.now));
    CHECK(!r.game.radio_on);

    Rig r2;   // radio on by the game's own doing: left alone
    r2.game.tune(0x1111u);
    r2.run(0.5);
    r2.pr.shutdown(r2.game, RadioObserver::read(r2.game, r2.now));
    CHECK(r2.game.radio_on);
    CHECK_EQ(r2.game.turn_off_calls, 0);
}

TEST("custom station: selection by hash, validation against the live registry")
{
    FakeGame g;
    g.stations = {0x1111u, 0x4C415251u, 0x3333u};
    CustomStationBinding b;
    StationHandshake h;
    h.state = StationHandshake::State::Ready;
    h.station_hash = 0x4C415251u;
    h.station_index = 1;
    b.set_handshake(h);
    b.validate(g);
    CHECK(b.bound());
    g.tune(0x4C415251u);
    CHECK(b.is_selected(RadioObserver::read(g, 0)));
    g.tune(0x3333u);
    CHECK(!b.is_selected(RadioObserver::read(g, 0)));
    g.tune(0x4C415251u);
    g.radio_on = false;
    CHECK(!b.is_selected(RadioObserver::read(g, 0)));
    g.stations[1] = 0x9999u;   // slot taken over: drop the binding
    b.validate(g);
    CHECK(!b.bound());
}
