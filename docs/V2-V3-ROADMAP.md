# V2 / V3: research and path (not implemented)

V2 and V3 are **research only**. Nothing below is implemented, and `GMM_FEATURE_PHONE_APP` can't be turned on.
Implementation starts only when you explicitly authorize it.

## V2: Cellphone music app

Goal: an app on the in-game phone to browse and play the game's songs (by station, artist, song) on demand,
plus YouTube playlists, with play/pause/next/previous.

### What VISE already offers (documented, mostly not yet run in game)

| Need | VISE API | Status in VISE docs |
|---|---|---|
| App icon on the phone grid | `vise.gameui.phone.app_add(name, label?, icon?)` (Luau) | "M1 live", not run in game |
| Know when the phone is open / where | `phone.is_open`, `phone.screen_rect` | documented |
| Draw the app screen | live RGBA8 canvas API + `scripts/lib/phone_app.luau` helper | documented, with example `phone_app_arcade.luau` |
| Input inside the app | VISE input API (keys/pad) | documented |

So a V2 app is a Luau UI (phone screen) that talks to the native plugin, which owns audio and state. The
same handshake idea is used today for the wheel slot, extended to a small command/state channel (Luau
writes commands to its storage file, and the plugin publishes state to a file the Luau side reads, or via
a VISE menu bridge).

### Playing the game's own songs on demand

VISE's native table has the natives a song browser would use (hashes from `vise_natives.hpp`):

| Native | Hash | Use |
|---|---|---|
| `AUDIO::_FORCE_RADIO_STATION_TRACK` | `0x998A94AA11CD5714` | play a chosen track on a station |
| `AUDIO::GET_CURRENT_TRACK_SOUND_NAME` | `0x82C12348BE8EF532` | current track id (`i32->u32`) |
| `AUDIO::_GET_CURRENT_TRACK_DURATION` / `_TIME` / `_TIME_REMAINING` | `0xBD161DCEA2827A85` / `0x9F04FC8DDB7DC4CA` / `0xC5B48E0FBDE625BF` | progress bar |
| `AUDIO::_SKIP_RADIO_CURRENT_TRACK_TO_TIME` | `0xB5F36A8274590B89` | seek / restart |
| `AUDIO::_SET_RADIO_STATION_MUSIC_ONLY` | `0xFD2745E884486216` | no DJ/ads in "song mode" |
| `AUDIO::_FIND_ENTITY_RADIO_ARTIST_TEXT` / `_SONG_TEXT` | `0x4561E0BA4D1CE9CA` / `0x2698153DBC2B0B9A` | artist/title for the UI |
| `AUDIO::LOCK_/UNLOCK_RADIO_STATION_TRACK_LIST` | `0x22D9B7EEC3D13712` / `0x244BE52884A66C63` | keep a track list stable |

**Unverified:** VISE documents the argument signature only for `GET_CURRENT_TRACK_SOUND_NAME`. The others'
argument types and behaviour in this build must be probed in game first, just as V1's natives are logged
by the probe. Station track lists are data (`.dat151` audio metadata), so the song library is read from
the player's own game at runtime. **No music is ever extracted or redistributed.**

### V2 plan (once authorized)

1. **Probe build** (Luau + plugin, diagnostics only): log track ids, durations and artist/title text while
   driving, and test `_FORCE_RADIO_STATION_TRACK` on one station.
2. `library/`: build the song index (station → tracks → artist/title) at runtime and cache it per game build.
3. `OnDemandSource : IPlaybackSource` (`SourceKind::OnDemand`): uses a station as the "player" in music-only
   mode, forces tracks, and handles next/previous/queue. The AudioArbiter already treats a request from the app
   as "last request wins".
4. `queue/`: queue, shuffle and repeat, shared with the YouTube station's playlist logic.
5. Phone UI (Luau): Stations / Artists / Songs / YouTube tabs, now-playing bar, and controls. It sends
   commands to the plugin.
6. Tests: library and queue unit tests; the app flow against FakeGame; then the in-game checklist.

Risks: forcing tracks may affect the station for the world too (cars, other emitters), and on-foot playback
depends on V1's portable radio result. If either fails, on-demand playback uses the plugin's own audio
path, playing the game's audio streamed from the player's install, which needs reverse-engineering and is
**not** assumed possible.

## V3: Unified release

- **One download**: one zip, one installer (the V1 installer extended with the V2 Luau files).
- **One install**: `plugins\ghostys-music.asi` + `plugins\ghostys-music\` + `scripts\ghostys_music*`.
- **One config**: `ghostys-music.ini` already has `[features]`. V2 adds `phone_app=1` and a `[phone]`
  section. Old files keep working, and missing keys get defaults.
- **One audio system**: already true. The Mixer, AudioArbiter and IPlaybackSource are shared. V2's
  `OnDemandSource` registers with the same arbiter, so the phone app, the wheel's YouTube station and native
  stations can never play over each other.
- Release flow: `v2/phone-app` merges to `main` after its checklist passes. Then `v3/unified` does
  integration and migration testing and ships `v3.0.0`.
