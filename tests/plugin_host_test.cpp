// Loads the built plugin (ghostys-music.so) exactly as VISE does: dlopen,
// vise_plugin_init with a host table, ticks, vise_plugin_shutdown. The host's
// invoke_native answers from a FakeGame by native hash, checking the argument
// cells the plugin sends against VISE's documented layouts. Any native the
// plugin calls that is not in the expected list fails the test.
#include "fake_game.hpp"

#include <vise.hpp>
#include <vise_natives.hpp>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

#include <bit>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>

namespace N = vise::natives;
using gmm::test::FakeGame;

namespace {

FakeGame g_game;
vise_tick_fn g_tick = nullptr;
int g_failures = 0;
std::map<std::uint64_t, int> g_calls;
std::string g_host_log;

#define EXPECT(c)                                                                     \
    do {                                                                              \
        if (!(c)) {                                                                   \
            std::fprintf(stderr, "FAILED: %s (%s:%d)\n", #c, __FILE__, __LINE__);     \
            ++g_failures;                                                             \
        }                                                                             \
    } while (0)

void ret_bool(vise_native_ctx_v1* c, bool v) { c->returns[0] = v ? 1 : 0; c->return_count = 1; }
void ret_u32(vise_native_ctx_v1* c, std::uint32_t v) { c->returns[0] = v; c->return_count = 1; }
void ret_i32(vise_native_ctx_v1* c, std::int32_t v) { c->returns[0] = static_cast<std::uint32_t>(v); c->return_count = 1; }
void ret_handle(vise_native_ctx_v1* c, gmm::EntityRef e) { c->returns[0] = e.lo; c->returns[1] = e.hi; c->return_count = 2; }
gmm::EntityRef arg_handle(const vise_native_ctx_v1* c, int at) { return {c->args[at], c->args[at + 1]}; }

void VISE_CALL host_log(void*, vise_log_level_t, vise_str_view_t m) { g_host_log.append(m.data, m.len).append("\n"); }
vise_status_t VISE_CALL host_register_tick(void*, vise_tick_fn fn, void*, vise_handle_t* out)
{
    g_tick = fn;
    *out = {1, 1};
    return VISE_OK;
}
vise_status_t VISE_CALL host_unregister_tick(void*, vise_handle_t) { g_tick = nullptr; return VISE_OK; }
vise_status_t VISE_CALL host_query_capability(void*, vise_str_view_t name, int32_t* out)
{
    const std::string n(name.data, name.len);
    *out = (n == "script_tick" || n == "natives") ? 1 : 0;
    return VISE_OK;
}
vise_status_t VISE_CALL host_register_ui(void*, vise_str_view_t, vise_ui_fn, void*, vise_handle_t*) { return VISE_ERR_NOT_SUPPORTED; }
vise_status_t VISE_CALL host_unregister_ui(void*, vise_handle_t) { return VISE_ERR_NOT_SUPPORTED; }
vise_status_t VISE_CALL host_invoke_interface(void*, uint32_t, uint32_t, vise_native_ctx_v1*) { return VISE_ERR_NOT_SUPPORTED; }
vise_status_t VISE_CALL host_resolve(void*, vise_str_view_t, uint64_t*) { return VISE_ERR_NOT_FOUND; }

vise_status_t VISE_CALL host_invoke_native(void*, uint64_t hash, vise_native_ctx_v1* c)
{
    EXPECT(c && c->size == sizeof(vise_native_ctx_v1));
    ++g_calls[hash];
    const auto argc = c->arg_count;
    switch (hash) {
    case N::PLAYER::PLAYER_PED_ID: EXPECT(argc == 0); ret_handle(c, g_game.player_ped()); return VISE_OK;
    case N::PED::GET_VEHICLE_PED_IS_USING:
        EXPECT(argc == 3);   // Ped (2 cells) + BOOL
        EXPECT(arg_handle(c, 0) == g_game.player_ped());
        ret_handle(c, g_game.vehicle_ped_is_using(arg_handle(c, 0)));
        return VISE_OK;
    case N::PED::IS_PED_DEAD_OR_DYING: EXPECT(argc == 3); ret_bool(c, g_game.dead); return VISE_OK;
    case N::ANIMSCENE::_IS_CUTSCENE_PLAYING: EXPECT(argc == 0); ret_bool(c, g_game.cutscene); return VISE_OK;
    case N::CAMERA::IS_SCREEN_FADED_OUT: EXPECT(argc == 0); ret_bool(c, g_game.faded); return VISE_OK;
    case N::AUDIO::DOES_PLAYER_VEH_HAVE_RADIO: EXPECT(argc == 0); ret_bool(c, g_game.player_vehicle_has_radio()); return VISE_OK;
    case N::AUDIO::_GET_LOCAL_PLAYER_RADIO_IS_ON: EXPECT(argc == 0); ret_bool(c, g_game.local_player_radio_on()); return VISE_OK;
    case N::AUDIO::_GET_PLAYER_RADIO_STATION_HASH: EXPECT(argc == 0); ret_u32(c, g_game.player_station_hash()); return VISE_OK;
    case N::AUDIO::GET_PLAYER_RADIO_STATION_INDEX: EXPECT(argc == 0); ret_i32(c, g_game.player_station_index()); return VISE_OK;
    case N::AUDIO::IS_RADIO_RETUNING: EXPECT(argc == 0); ret_bool(c, false); return VISE_OK;
    case N::AUDIO::GET_NUM_UNLOCKED_RADIO_STATIONS: EXPECT(argc == 0); ret_i32(c, g_game.unlocked_station_count()); return VISE_OK;
    case N::AUDIO::GET_RADIO_STATION_NAME:
        EXPECT(argc == 1);
        ret_u32(c, g_game.station_hash_at(static_cast<std::int32_t>(c->args[0])));
        return VISE_OK;
    case N::AUDIO::_TURN_PLAYER_RADIO_ON: EXPECT(argc == 1 && c->args[0] == 1); ret_bool(c, g_game.turn_player_radio_on(true)); return VISE_OK;
    case N::AUDIO::_TURN_PLAYER_RADIO_OFF: EXPECT(argc == 1); g_game.turn_player_radio_off(true); c->return_count = 0; return VISE_OK;
    case N::AUDIO::_SET_ENTITY_RADIO_VOLUME: {
        EXPECT(argc == 4);   // Entity (2 cells) + f32 + BOOL
        const float v = std::bit_cast<float>(static_cast<std::uint32_t>(c->args[2]));
        EXPECT(c->args[3] == 0);
        ret_bool(c, g_game.set_entity_radio_volume(arg_handle(c, 0), v));
        return VISE_OK;
    }
    default:
        std::fprintf(stderr, "FAILED: unexpected native 0x%016llX\n", static_cast<unsigned long long>(hash));
        ++g_failures;
        return VISE_ERR_NOT_FOUND;
    }
}

void tick_for(double seconds)
{
    const int n = static_cast<int>(seconds * 60);
    for (int i = 0; i < n; ++i) {
        g_game.frame();
        if (g_tick)
            g_tick(nullptr, 1.0 / 60.0);
        std::this_thread::sleep_for(std::chrono::microseconds(16667));   // real time: the plugin's file poller runs on a wall clock
    }
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <ghostys-music.so>\n", argv[0]);
        return 2;
    }
    namespace fs = std::filesystem;
    // Work on a copy in a fresh temp folder: the test creates and deletes the
    // plugin's data and scripts folders next to the module it loads, which must
    // never be a real install.
#if defined(_WIN32)
    const auto pid = static_cast<unsigned long>(GetCurrentProcessId());
#else
    const auto pid = static_cast<unsigned long>(::getpid());
#endif
    const fs::path root = fs::temp_directory_path() / ("gmm-plugin-host-" + std::to_string(pid));
    fs::remove_all(root);
    fs::create_directories(root / "plugins");
    const fs::path module = root / "plugins" / fs::path(argv[1]).filename();
    fs::copy_file(fs::absolute(argv[1]), module, fs::copy_options::overwrite_existing);
    const fs::path data = module.parent_path() / "ghostys-music";
    const fs::path scripts = root / "scripts";
    fs::create_directories(data);
    fs::create_directories(scripts / ".data");
    std::ofstream(data / "ghostys-music.ini") << "[youtube]\nauto_download_tools=0\nauto_update_ytdlp=0\n";
    std::ofstream(scripts / "ghostys_music_station.luau") << "-- placeholder for the test\n";
    // Left by an earlier session: must not be trusted.
    std::ofstream(scripts / ".data" / "ghostys_music_station.json")
        << R"({"state":"ready","station_hash":"0x00001111","station_index":"0","nonce":"old"})";

#if defined(_WIN32)
    HMODULE lib = LoadLibraryW(module.wstring().c_str());
    if (!lib) {
        std::fprintf(stderr, "LoadLibrary failed: %lu\n", GetLastError());
        return 1;
    }
    const auto sym = [&](const char* n) { return reinterpret_cast<void*>(GetProcAddress(lib, n)); };
#else
    void* lib = dlopen(module.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        std::fprintf(stderr, "dlopen failed: %s\n", dlerror());
        return 1;
    }
    const auto sym = [&](const char* n) { return dlsym(lib, n); };
#endif
    auto init = reinterpret_cast<vise_plugin_entry_fn>(sym("vise_plugin_init"));
    auto shutdown = reinterpret_cast<vise_plugin_shutdown_fn>(sym("vise_plugin_shutdown"));
    EXPECT(init && shutdown);
    if (!init || !shutdown)
        return 1;

    vise_host_api_v1 host{};
    host.size = sizeof(host);
    host.abi_major = VISE_ABI_MAJOR;
    host.abi_minor = VISE_ABI_MINOR;
    host.ctx = &host;
    host.log = &host_log;
    host.register_tick = &host_register_tick;
    host.unregister_tick = &host_unregister_tick;
    host.query_capability = &host_query_capability;
    host.register_ui = &host_register_ui;
    host.unregister_ui = &host_unregister_ui;
    host.invoke_native = &host_invoke_native;
    host.invoke_interface = &host_invoke_interface;
    host.resolve_native_name = &host_resolve;

    vise_plugin_info_v1 info{};
    info.size = sizeof(info);
    EXPECT(init(&host, &info) == VISE_OK);
    EXPECT(std::string(info.name.data, info.name.len) == "ghostys-music");
    EXPECT(g_tick != nullptr);
    EXPECT(init(&host, &info) == VISE_ERR_ALREADY_REGISTERED);

    // 1. Driving with the radio on, then getting out: the native radio continues on foot.
    g_game.stations = {0x1111u, 0x2222u, 0x4C415251u};
    g_game.enter_vehicle(42);
    g_game.tune(0x1111u);   // the station the stale file names
    tick_for(1.0);
    g_game.exit_vehicle();
    g_game.radio_on = false;   // the game drops the player radio as the player gets out
    tick_for(2.0);
    EXPECT(g_game.volume_calls.empty());   // the stale slot 0 was not taken for ours
    EXPECT(g_game.turn_on_calls >= 1);
    EXPECT(g_game.radio_on);
    EXPECT(g_game.player_station_hash() == 0x1111u);

    // 2. The Luau companion reports the YouTube station's wheel slot.
    std::ofstream(scripts / ".data" / "ghostys_music_station.json")
        << R"({"state":"ready","station_hash":"0x4C415251","station_index":"2","label":"Ghostys YouTube Radio","nonce":"t"})";
    tick_for(1.5);   // the handshake poller reads the file once a second
    g_game.enter_vehicle(43);
    g_game.tune(0x4C415251u);
    tick_for(1.0);
    EXPECT(!g_game.volume_calls.empty() && g_game.volume_calls.back().second == 0.0f);
    g_game.tune(0x2222u);
    tick_for(0.5);
    EXPECT(!g_game.volume_calls.empty() && g_game.volume_calls.back().second == 1.0f);

    shutdown(&host);
    EXPECT(g_tick == nullptr);
#if defined(_WIN32)
    FreeLibrary(lib);
#else
    dlclose(lib);
#endif

    const auto log_text = [&] {
        std::ifstream f(data / "ghostys-music.log");
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }();
    EXPECT(log_text.find("portable radio") != std::string::npos);
    EXPECT(log_text.find("verified in the live station registry") != std::string::npos);
    EXPECT(log_text.find("ignoring the wheel slot left from an earlier session") != std::string::npos);
    EXPECT(g_host_log.find("ghostys-music: ") != std::string::npos);
    EXPECT(fs::exists(data / "youtube.txt"));

    std::printf("natives called:");
    for (const auto& [h, n] : g_calls)
        std::printf(" %016llX x%d", static_cast<unsigned long long>(h), n);
    std::printf("\nplugin host test: %s\n", g_failures == 0 ? "PASSED" : "FAILED");
    if (g_failures) {
        std::printf("---- plugin log ----\n%s\n", log_text.c_str());
    }
    std::error_code ec;
    fs::remove_all(root, ec);
    return g_failures == 0 ? 0 : 1;
}
