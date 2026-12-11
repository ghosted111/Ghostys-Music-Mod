// VISE plugin entry for Ghostys Music Mod (ABI 1.1).
// Loads as plugins/ghostys-music.asi; keeps its own files in plugins/ghostys-music/.
#include "app/app.hpp"
#include "core/config.hpp"
#include "core/ini.hpp"
#include "core/log.hpp"
#include "game/vise_game.hpp"
#include "platform/files.hpp"

#include <vise.hpp>

#include <memory>
#include <string>

namespace {

struct PluginState {
    vise::Host host{nullptr};
    vise_handle_t tick{};
    std::unique_ptr<gmm::ViseGame> game;
    std::unique_ptr<gmm::App> app;
};

PluginState* g_state = nullptr;

void host_log(gmm::log::Level lvl, std::string_view line)
{
    if (!g_state || !g_state->host)
        return;
    vise_log_level_t l = VISE_LOG_INFO;
    switch (lvl) {
    case gmm::log::Level::Debug: l = VISE_LOG_DEBUG; break;
    case gmm::log::Level::Info: l = VISE_LOG_INFO; break;
    case gmm::log::Level::Warn: l = VISE_LOG_WARN; break;
    case gmm::log::Level::Error: l = VISE_LOG_ERROR; break;
    }
    g_state->host.log(l, line);
}

void VISE_CALL on_tick(void*, double dt)
{
    try {
        if (!g_state || !g_state->app)
            return;
        g_state->app->tick(dt);
        gmm::log::drain_to_host(&host_log);
    } catch (...) {
        // Never let an exception cross the C ABI.
    }
}

gmm::AppPaths make_paths(const gmm::Config& cfg)
{
    gmm::AppPaths p;
    p.plugins_dir = gmm::platform::module_directory();
    p.data_dir = gmm::platform::join(p.plugins_dir, "ghostys-music");
    const std::string game_dir = gmm::platform::parent_dir(p.plugins_dir);
    if (cfg.scripts_dir.empty())
        p.scripts_dir = gmm::platform::join(game_dir, "scripts");
    else
        p.scripts_dir = gmm::platform::is_absolute(cfg.scripts_dir) ? cfg.scripts_dir
                                                                    : gmm::platform::join(game_dir, cfg.scripts_dir);
    return p;
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    try {
        const vise::Host api(host);
        if (const auto st = api.check(); st != VISE_OK)
            return st;
        if (g_state)
            return VISE_ERR_ALREADY_REGISTERED;
        if (!api.has_capability("script_tick"))
            return VISE_ERR_NOT_SUPPORTED;
        if (const auto st = vise::fill_info(info, "ghostys-music", GMM_VERSION_STRING, "Ghostys Music Mod"); st != VISE_OK)
            return st;

        auto state = std::make_unique<PluginState>();
        state->host = api;

        // Settings: plugins/ghostys-music/ghostys-music.ini (created with defaults on first start).
        const std::string data_dir = gmm::platform::join(gmm::platform::module_directory(), "ghostys-music");
        gmm::platform::create_dirs(data_dir);
        const std::string ini_path = gmm::platform::join(data_dir, "ghostys-music.ini");
        auto ini_text = gmm::platform::read_text_file(ini_path);
        if (!ini_text) {
            gmm::platform::write_text_file(ini_path, gmm::default_config_text());
            ini_text = gmm::default_config_text();
        }
        gmm::Config cfg = gmm::load_config_text(*ini_text);
        if (cfg.log_to_file)
            gmm::log::open_file(gmm::platform::join(data_dir, "ghostys-music.log"));
        GMM_LOGI("Ghostys Music Mod %s (V1 Portable Radio) loading; natives=%s", GMM_VERSION_STRING,
                 api.has_natives() ? "yes" : "no (offline host: the mod stays idle)");

        gmm::AppPaths paths = make_paths(cfg);
        GMM_LOGI("paths: data=%s scripts=%s", paths.data_dir.c_str(), paths.scripts_dir.c_str());

        state->game = std::make_unique<gmm::ViseGame>(api);
        state->app = std::make_unique<gmm::App>(*state->game, std::move(cfg), std::move(paths),
                                                gmm::platform::create_input_device(),
                                                gmm::platform::create_audio_output());

        // Start the background work before the game can call us: if anything
        // here throws, nothing is registered yet and `state` (the only owner)
        // cleans up exactly once while unwinding.
        state->app->start();

        g_state = state.get();
        vise_handle_t handle{};
        if (const auto st = api.register_tick(&on_tick, nullptr, &handle); st != VISE_OK) {
            g_state = nullptr;
            state->app->shutdown();
            gmm::log::close_file();
            return st;   // `state` is freed here
        }
        state->tick = handle;
        state.release();   // owned through g_state until vise_plugin_shutdown
        try {
            gmm::log::drain_to_host(&host_log);
        } catch (...) {
        }
        return VISE_OK;
    } catch (...) {
        // Only reachable before the tick was registered and before ownership
        // moved to g_state; the unique_ptr has already freed the state.
        g_state = nullptr;
        gmm::log::close_file();
        return VISE_ERR_INTERNAL;
    }
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host)
{
    try {
        if (!g_state || g_state->host.get() != host)
            return;
        if (vise_handle_valid(g_state->tick))
            (void)g_state->host.unregister_tick(g_state->tick);
        if (g_state->app)
            g_state->app->shutdown();
        gmm::log::drain_to_host(&host_log);
        g_state->app.reset();
        g_state->game.reset();
        gmm::log::close_file();
        delete g_state;
        g_state = nullptr;
    } catch (...) {
        g_state = nullptr;
    }
}
