# V1 research notes

Everything here comes from public sources that were read, not guessed. Where something is not known, it says
so. Sources: VISE at commit `b76f6f2a453f370260f043af51156bcf8b14eb5f` (MIT; SDK headers vendored in
`third_party/vise-sdk/`), plus the READMEs and sources of the radio mods listed under
[Licensing](#licensing-review) (read as references only).

## Platform

- Game: GTA VI 1.0.2.1 (Xbox Series build `game_scarlett_master.exe`), run on PC through a "runner"
  (Larp/CNF-Larp, LARPSLOP, VIctory, ReVIctory, Vesper).
- Script extender: **VISE**. Native plugins are `plugins\*.asi` (DLLs) exporting `vise_plugin_init` /
  `vise_plugin_shutdown`, C ABI 1.1 (`vise_host_api_v1`). Luau scripts live in `scripts\` next to
  `plugins\`; both are resolved from the same runner root (`core_config.hpp`: `plugins_dir = "plugins"`,
  `scripts_dir = "scripts"`).
- Natives are called with `invoke_native(hash, ctx)`. Arguments are 64-bit cells; a 16-byte entity handle
  takes two cells, and a returned handle takes `returns[0..1]`. `f32` goes in the low 32 bits of a cell.

## Natives used by V1

All hashes are from VISE's `vise_natives.hpp`. The signatures are VISE's documented ones. The plugin-host
test checks that the plugin sends exactly these argument layouts.

| Native | Hash | Signature | Used for |
|---|---|---|---|
| `PLAYER::PLAYER_PED_ID` | `0x6471F11FF69D8A77` | `->h` | player ped |
| `PED::GET_VEHICLE_PED_IS_USING` | `0xE5D157829F6B52FE` | `h,b->h` | in a vehicle? which one |
| `PED::IS_PED_DEAD_OR_DYING` | `0x7736AFC7CCE82124` | `h,b->b` | suspend while dead |
| `ANIMSCENE::_IS_CUTSCENE_PLAYING` | `0x5729033625EDA6F2` | `->b` | suspend in cutscenes |
| `CAMERA::IS_SCREEN_FADED_OUT` | `0x20D007B80AB8D37F` | `->b` | suspend during fades/loading |
| `AUDIO::DOES_PLAYER_VEH_HAVE_RADIO` | `0x0045375EEF69681D` | `->b` | vehicles without a radio |
| `AUDIO::_GET_LOCAL_PLAYER_RADIO_IS_ON` | `0x5B3F2FC4B516FABC` | `->b` | radio on/off |
| `AUDIO::_GET_PLAYER_RADIO_STATION_HASH` | `0x0329D4DB2FC4C2D5` | `->u32` | current station (0 when off) |
| `AUDIO::GET_PLAYER_RADIO_STATION_INDEX` | `0x3F95236C1750883B` | `->i32` | current wheel index (255 when off) |
| `AUDIO::IS_RADIO_RETUNING` | `0xB5DEB19A5EAE58C6` | `->b` | logged only |
| `AUDIO::GET_NUM_UNLOCKED_RADIO_STATIONS` | `0xAF1FE2180E9DF134` | `->i32` | station table |
| `AUDIO::GET_RADIO_STATION_NAME` | `0xFB9357464D7135EA` | `i32->u32` | station table; `joaat("OFF")=0x077E9145` when invalid |
| `AUDIO::_TURN_PLAYER_RADIO_ON` | `0x5F757FE3CEA9DC72` | `b->b` | portable radio activation |
| `AUDIO::_TURN_PLAYER_RADIO_OFF` | `0xCCF4C8D984F88D22` | `b->` | YouTube hotkey mode, unload |
| `AUDIO::_SET_ENTITY_RADIO_VOLUME` | `0x3ABE57D595F9AD3F` | `h,f32,b->b` | mute the vehicle radio under the YouTube station |

Not available in this build: GTA V's `SET_MOBILE_RADIO_ENABLED_DURING_GAMEPLAY` / `SET_MOBILE_PHONE_RADIO_STATE`
(not in VISE's table). Entity radio emitters apply to vehicles and objects, not peds.

## Headphones

- The on-foot radio is tied to a **headphones wardrobe item**. VISE's own wardrobe tables
  (`plugins/vise-menu/src/wardrobe_logic.hpp`, category 21) name the headphone component hashes
  `0xBCC9A791` / `0xC721C2AB` / `0x29972BF5` (headphones / alt / proxy).
- **How the game gates the radio on that item is not publicly reverse-engineered.** No public source shows
  whether the gate is in the radio wheel, in the player-radio state, or in both.
- Equipping the item (even invisibly) was rejected. It touches appearance and inventory, and those are
  saved, which the requirements forbid.
- **V1 approach:** keep the player's own intent ("I was listening to X when I got out"), and on foot call the
  game's own `AUDIO::_TURN_PLAYER_RADIO_ON(true)` with bounded retries. If the game reverts it within 1.5 s,
  or 4 attempts have no effect, the mod stops (status *Ineffective*) and logs a pointer to TESTING.md. It
  never fights the game in a loop, and it never treats the game's own revert as the player's choice.
- **Unknown until tested in game:** (1) whether that call keeps the radio on without headphones; (2) whether
  the radio wheel opens on foot without headphones. If (1) works but (2) doesn't, the wheel works only in
  vehicles, but the chosen station keeps playing outside them. If (1) fails, V1 needs a hook found by
  reverse-engineering, which can't be done without the game binary.

## Radio wheel station (YouTube)

- The only public way to add a wheel station is VISE's **Luau-only** `vise.gameui.radio.station_add(label,
  picture)` (`docs/ui/radio.md`, "byte-checked and fake-tested, not yet run in game"). It is not in the
  C ABI that `.asi` plugins get, so V1 ships a small Luau companion (`scripts/ghostys_music_station.luau`).
  The companion tells the plugin which slot it got through its `vise.storage` file
  (`scripts/.data/ghostys_music_station.json`, written atomically by VISE).
- VISE **replaces a visible stock slot**: WKTT (index 20) first, then 19, 18, ... The station count is
  unchanged, so the replaced station is gone from the wheel for that session.
- VISE: "Audio for a new station is not implemented ... a live press can select the station but stay silent."
  The plugin plays the YouTube audio itself and mutes the vehicle's game radio while it does.
  GTA6 Custom Radio's README reports that its cloned station can sometimes play the original song
  underneath, so this is test item C3.
- The label goes through VISE's text hook. If that hook is off, VISE keeps the stock key, and
  `GET_RADIO_STATION_NAME(index)` may not change. The companion then falls back to VISE's documented slot
  order (log `documented_slot_order`), and the plugin re-checks the hash at that index every 3 s.

## Licensing review

| Project | What it is | License | Used? |
|---|---|---|---|
| [VISE](https://github.com/letilav0/VISE) | script extender + SDK | MIT | SDK headers vendored with notice |
| [yt-playlist-radio](https://github.com/dkznnsx/yt-playlist-radio) | ships a prebuilt `gta6-custom-radio.asi` + `youtube.txt` | **none** | playlist *format* only (a format is not code) |
| [GTA-6-Custom-Radio-Station](https://github.com/kunaiss/GTA-6-Custom-Radio-Station) | source of that `.asi` | **none** (all rights reserved) | no |
| [GTA6-FM](https://github.com/mastersword64/GTA6-FM) | original PS5 mod | "as-is for educational and personal use" (no redistribution grant) | no |
| yt-dlp / deno / ffmpeg | helper programs | Unlicense / MIT / GPL build | downloaded on the user's PC from official releases, run as separate processes, never bundled |

Conclusion: without a license, the YouTube radio's code and binary can't be integrated or redistributed. Ghostys
Music Mod is a separate implementation that reads the same `youtube.txt` format, so users don't need the original
mod and existing playlist files keep working. To reuse anything beyond the format, ask the authors (kunaiss,
dkznnsx) for permission or a license.

## Missing requirements (can't be done from the build machine)

1. **The game and a runner**: every in-game question above (see [TESTING.md](TESTING.md)).
2. **The game binary** for reverse-engineering, only if the headphone gate blocks `_TURN_PLAYER_RADIO_ON`.
3. **The GitHub repository** `ghosted111/Ghostys-Music-Mod` was not reachable from the build session.
   See the top-level README.
