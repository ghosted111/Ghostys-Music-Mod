#include "testing.hpp"

#include "core/config.hpp"
#include "core/handshake.hpp"
#include "core/ini.hpp"
#include "core/text.hpp"
#include "input/bindings.hpp"
#include "input/input_router.hpp"

using namespace gmm;

TEST("text: joaat matches RAGE values used by VISE")
{
    CHECK_EQ(text::joaat("OFF"), 0x077E9145u);   // vise_game.hpp kRadioOff
    CHECK_EQ(text::joaat("off"), 0x077E9145u);
    CHECK_EQ(text::joaat("Radio_Genre_All"), 0x73BBEA9Cu);
}

TEST("text: parse helpers")
{
    CHECK(text::parse_int("0x14") == 20);
    CHECK(text::parse_int(" 42 ") == 42);
    CHECK(!text::parse_int("4x2").has_value());
    CHECK(text::parse_bool("Yes") == true);
    CHECK(text::parse_bool("0") == false);
    CHECK(!text::parse_bool("maybe").has_value());
    CHECK_EQ(text::sanitize_display("a\tb\nc", 10), std::string("abc"));
    // Never cuts a UTF-8 sequence in half.
    CHECK_EQ(text::sanitize_display("ab\xC3\xA9", 3), std::string("ab"));
}

TEST("ini: sections, comments, quotes, inline comments")
{
    const auto ini = Ini::parse("\xEF\xBB\xBF; header\n[A]\nkey = value ; note\nq=\"x ; y\"\n[b]\nN=0x10\nbad line\n");
    CHECK_EQ(ini.get_string("a", "KEY", ""), std::string("value"));
    CHECK_EQ(ini.get_string("A", "q", ""), std::string("x ; y"));
    CHECK_EQ(ini.get_int("B", "n", 0, 0, 100), 16LL);
    CHECK_EQ(ini.get_int("B", "n", 0, 0, 10), 10LL);   // clamped
    CHECK_EQ(ini.warnings().size(), std::size_t{1});
}

TEST("config: defaults file parses to the built-in defaults")
{
    const Config from_text = load_config_text(default_config_text());
    const Config builtin{};
    CHECK(from_text.warnings.empty());
    CHECK_EQ(from_text.feature_portable_radio, builtin.feature_portable_radio);
    CHECK_EQ(from_text.feature_youtube_station, builtin.feature_youtube_station);
    CHECK(from_text.portable_mode == builtin.portable_mode);
    CHECK(from_text.portable_activation == builtin.portable_activation);
    CHECK(from_text.youtube_activation == builtin.youtube_activation);
    CHECK_EQ(from_text.key_volume_up, builtin.key_volume_up);
    CHECK_EQ(from_text.key_volume_down, builtin.key_volume_down);
    CHECK_EQ(from_text.pad_next_track, builtin.pad_next_track);
    CHECK_EQ(from_text.activation_max_attempts, builtin.activation_max_attempts);
    CHECK_EQ(from_text.cache_mb, builtin.cache_mb);
    CHECK_EQ(from_text.buffer_ms, builtin.buffer_ms);
    CHECK_EQ(from_text.station_script, builtin.station_script);
}

TEST("config: CRLF file (as shipped and as Notepad saves it) parses the same")
{
    std::string crlf;
    for (char c : default_config_text() + "[youtube]\nvolume=40\n[input]\nkey_youtube_toggle=F7\n") {
        if (c == '\n')
            crlf += '\r';
        crlf += c;
    }
    const Config c = load_config_text(crlf);
    CHECK(c.warnings.empty());
    CHECK_EQ(c.youtube_volume, 40);
    CHECK_EQ(c.key_youtube_toggle, std::string("F7"));
    CHECK_EQ(c.station_script, std::string("ghostys_music_station"));
}

TEST("config: unknown values warn and fall back; V2 flag is refused")
{
    const Config c = load_config_text("[portable_radio]\nmode=sometimes\n[youtube]\nactivation=both\nvolume=250\n[features]\nphone_app=1\n");
    CHECK(c.portable_mode == PortableMode::Auto);
    CHECK(c.youtube_activation == YoutubeActivation::Both);
    CHECK_EQ(c.youtube_volume, 100);
    CHECK_EQ(c.warnings.size(), std::size_t{2});
}

TEST("handshake: flat JSON as VISE storage writes it")
{
    const auto obj = parse_flat_json_object(
        R"({"state":"ready","station_hash":"0x4C415251","station_index":"20","label":"Ghostys \"YT\" Radio\u00e9","n":5,"nested":{"a":[1,2]}})");
    CHECK(obj.has_value());
    CHECK_EQ(obj->at("n"), std::string("5"));
    CHECK(obj->count("nested") == 0);
    const auto h = parse_station_handshake(
        R"({"state":"ready","station_hash":"0x4C415251","station_index":"20","label":"Ghostys YouTube Radio","nonce":"abc"})");
    CHECK(h.state == StationHandshake::State::Ready);
    CHECK_EQ(h.station_hash, 0x4C415251u);
    CHECK_EQ(h.station_index, 20);
    CHECK_EQ(h.label, std::string("Ghostys YouTube Radio"));
}

TEST("handshake: pending, failed and garbage")
{
    CHECK(parse_station_handshake(R"({"state":"pending","reason":"radio not ready"})").state == StationHandshake::State::Pending);
    const auto f = parse_station_handshake(R"({"state":"failed","reason":"not_supported"})");
    CHECK(f.state == StationHandshake::State::Failed);
    CHECK_EQ(f.reason, std::string("not_supported"));
    CHECK(parse_station_handshake("not json").state == StationHandshake::State::Missing);
    CHECK(parse_station_handshake(R"({"state":"ready"})").state == StationHandshake::State::Pending);
    CHECK(parse_station_handshake("{}").state == StationHandshake::State::Missing);
}

TEST("bindings: keys")
{
    CHECK(input::parse_key("F8") == 0x77);
    CHECK(input::parse_key("end") == 0x23);
    CHECK(input::parse_key("]") == 0xDD);
    CHECK(input::parse_key("[") == 0xDB);
    CHECK(input::parse_key("0x77") == 0x77);
    CHECK(input::parse_key("k") == 0x4B);
    CHECK(!input::parse_key("F99").has_value());
    CHECK(!input::parse_key("").has_value());
}

TEST("bindings: controller combos")
{
    const auto c = input::parse_pad_combo("RT+B");
    CHECK(c.has_value());
    CHECK(c->right_trigger);
    CHECK_EQ(c->buttons, input::pad::kB);
    CHECK(input::parse_pad_combo("")->empty());
    CHECK(!input::parse_pad_combo("RT+Q").has_value());
    CHECK_EQ(input::parse_pad_combo("lb+right")->buttons, static_cast<std::uint16_t>(input::pad::kLB | input::pad::kRight));
}

namespace {
struct ScriptedInput : platform::InputDevice {
    bool focus = true;
    int held_vk = -1;
    platform::PadState ps{};
    bool key_down(int vk) override { return vk == held_vk; }
    platform::PadState pad() override { return ps; }
    bool game_focused() override { return focus; }
};
} // namespace

TEST("input router: rising edges, combos, focus")
{
    Config cfg;
    input::InputRouter r(cfg);
    CHECK(r.warnings().empty());
    ScriptedInput in;
    in.held_vk = 0x23;   // END
    auto a = r.poll(in);
    CHECK(a.size() == 1 && a[0] == input::Action::NextTrack);
    CHECK(r.poll(in).empty());   // held: no repeat
    in.held_vk = -1;
    CHECK(r.poll(in).empty());
    in.ps.connected = true;
    in.ps.buttons = input::pad::kB;
    CHECK(r.poll(in).empty());   // B alone is not RT+B
    in.ps.right_trigger = 200;
    a = r.poll(in);
    CHECK(a.size() == 1 && a[0] == input::Action::NextTrack);
    in.ps = {};
    in.focus = false;
    in.held_vk = 0x77;   // F8 while alt-tabbed
    CHECK(r.poll(in).empty());
}
