# Architecture

One plugin (`ghostys-music.asi`), one settings file, one audio path, one small Luau companion. It's built so
V2 (phone music app) and V3 (unified release) add modules instead of rewriting V1.

```
                 VISE host (runner)
   ┌──────────────────────┴───────────────────────┐
   │ plugin_main.cpp   vise_plugin_init / tick     │      scripts/ghostys_music_station.luau
   │        │                                      │      (Luau: vise.gameui.radio.station_add)
   │        ▼                                      │                │ vise.storage JSON
   │      App ──────────────── handshake poller ◄──┼────────────────┘ (scripts/.data/*.json)
   │   ┌───┼──────────┬──────────────┬──────────┐ │
   │   ▼   ▼          ▼              ▼          ▼ │
   │ RadioObserver PortableRadio CustomStation InputRouter
   │   (IGame: ViseGame → natives)  Binding     (keys + XInput)
   │                     │                        │
   │               AudioArbiter ── focus ── IPlaybackSource
   │                     │           ├ NativeRadioSource (game plays it)
   │                     │           └ YtStation (CustomBroadcast)
   │                   Mixer ◄─ PcmRing ◄─ decoder thread ◄─ ffmpeg ◄─ cache ◄─ yt-dlp
   │                     │
   │               AudioOutput (waveOut)                                         │
   └──────────────────────────────────────────────────────────────────────────────┘
```

## Modules (`src/`)

| Folder | Responsibility | Spec item |
|---|---|---|
| `game/` | `IGame`: the only place that calls natives (`ViseGame`); `RadioProbe` diagnostics. Tests use `FakeGame`. | build independence, testability |
| `radio/radio_observer` | Polls game state at 10 Hz → `RadioSnapshot` + events (entered/exited vehicle, radio on/off, station changed, suspended). | eligibility |
| `radio/portable_radio` | Portable radio controller: player intent, bounded activation, revert detection, respects OFF, restores on unload. | V1 portable radio |
| `radio/custom_station` | Which wheel slot is "ours"; re-validated against the live station table. | YouTube on the native wheel |
| `audio/playback.hpp` | `IPlaybackSource`, `SourceKind {NativeRadio, CustomBroadcast, OnDemand}`, `TrackInfo`, `NowPlaying`. | shared playback interfaces |
| `audio/audio_arbiter` | Exactly one audible source; last request wins; no surprise auto-resume. | audio source management |
| `audio/mixer`, `pcm_ring` | 48 kHz s16 stereo mixer, fades, master volume, game-heartbeat silence (pause/alt-tab/loading), lock-free SPSC ring. | one audio system |
| `youtube/` | Playlist file, yt-dlp command lines, catalog cache, broadcast clock, `YtStation` (worker/prefetch/decoder threads). | YouTube station |
| `input/` | Key/pad parsing, edge-detected actions, only while the game window is focused. | input |
| `core/` | INI, config (one file for all features), log (file + host), text/joaat, handshake JSON. | config |
| `platform/` | Files, processes (job objects, no console windows), waveOut, XInput, tool download. Win32 + POSIX (tests). | — |
| `plugin/` | VISE entry points only. | — |

## Threads: nothing blocks the game thread

- **Game thread (VISE tick)**: reads natives (~15 calls at 10 Hz), runs the state machines, and drains the log
  to the host. It does no file I/O except the log's buffered write, no network and no waits.
- **Handshake poller**: reads the companion's small JSON file once a second.
- **YouTube worker**: playlists, catalogs, tool download and update, cache eviction. Also a **prefetcher**
  (downloads the next song), a **refresher** (re-reads playlists once a session) and a **decoder** (ffmpeg
  → ring).
- **Audio thread** (waveOut callback) pulls from the mixer.
- All child processes run below normal priority, without windows, inside a kill-on-close job object.

## How audio avoids overlap

- Native stations are played by the game. The mod only decides who has *focus*.
- When the YouTube station has focus in a vehicle, the vehicle's game radio is muted with
  `_SET_ENTITY_RADIO_VOLUME(veh, 0)` and restored on any change.
- In hotkey mode on foot, the native player radio is held off while YouTube plays, then given back.
- The mixer goes silent within 400 ms when ticks stop (pause menu, loading, alt-tab), so there's no orphaned
  audio.

## Feature flags

Compile time (CMake): `GMM_FEATURE_PORTABLE_RADIO`, `GMM_FEATURE_YOUTUBE_STATION` (V1, ON);
`GMM_FEATURE_PHONE_APP` (V2; forced OFF, configuring it ON is a hard error until V2 is authorized).
Runtime (`.ini`): `[features] portable_radio`, `youtube_station`.

## Versions and branches

- `VERSION` file → `GMM_VERSION_STRING`, the plugin info and the log header.
- Branches: `main` (releases), `v1/portable-radio` (V1 work). V2 work goes on `v2/phone-app` once authorized,
  V3 on `v3/unified`.
- Tags: `v1.0.0-alpha.1` = this build. V1 becomes `v1.0.0` after the in-game checklist passes.

## Tests (no game needed)

- `gmm_tests`: 39 tests covering config, parsing, the portable radio state machine against a simulated game
  (continuity, OFF, revert, cutscenes, vehicles), app focus/mute, and an end-to-end YouTube pipeline with fake
  yt-dlp/ffmpeg.
- `gmm_plugin_host_test`: loads the built plugin like VISE does and drives it with a fake host. It checks every
  native call's argument layout and that a stale handshake is ignored.
- `gmm_win_platform_test` (Windows): UTF-8 paths, process spawn/quoting/kill, waveOut, XInput.
- All pass on Linux, including under ASan/UBSan and TSan. The Windows tests build but haven't been run
  (no Windows on the build machine). They ship as `selftest\`.
