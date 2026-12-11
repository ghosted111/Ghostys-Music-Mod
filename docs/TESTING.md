# Ghostys Music Mod V1: in-game test checklist

V1 has been built and tested **outside the game only**: unit tests, a simulated game, and loading the
real plugin through VISE's plugin interface with a fake host. **Nothing has been run in GTA VI yet.**
This checklist answers the questions only the game can answer. Please go through it once and send back:

- `plugins\ghostys-music\ghostys-music.log` (the mod's log; it records every radio state change),
- VISE's own log (in your runner folder; the lines starting with `game ui radio:` and `ghostys-music:` matter),
- which runner you use (Larp, VIctory, ...), and your answers below (pass / fail / what happened).

Before you start: install as in [INSTALL.md](INSTALL.md). Leave `radio_probe=1` in the `.ini`. Close the
game before sending logs (the log is complete then). The log starts fresh every game start.

## A. Loading (1 minute)

| # | Do | Expect | Log line to look for |
|---|----|--------|----------------------|
| A1 | Start the game, load a save. | Game loads normally. | `Ghostys Music Mod 1.0.0-alpha.1 (V1 Portable Radio) loading; natives=yes` |
| A2 | — | The station table is read once. | `probe: NN unlocked stations: 0=0x... 1=0x...` (please send this line) |
| A3 | — | The wheel station was added (VISE log). | `ghostys-music: 'Ghostys YouTube Radio' on the wheel at index ...` |
| A4 | — | The plugin picked it up. | `youtube station: slot N verified in the live station registry` |

If A3 says `station not added yet` or `giving up`, copy the reason. That decides the fallback (hotkey mode).

## B. Portable radio: the main V1 question

Do **not** own or wear headphones for this part (check your wardrobe; the mod never adds them).

| # | Do | Expect |
|---|----|--------|
| B1 | Get in a car, turn the radio on, pick a music station. | Normal car radio. |
| B2 | Get out and walk away. | **The same station keeps playing** on foot, no gap or a short one, no second copy of the song. |
| B3 | Open the radio wheel on foot (same button as in a car). | **Does the wheel open?** Can you pick another station? Does it switch? |
| B4 | Pick OFF on the wheel on foot. | Radio stops and **stays off** (also after getting in and out of a car). |
| B5 | Pick a station on the wheel again on foot. | Radio plays again. |
| B6 | Get in a car while the radio plays on foot. | The car plays the same station; **no double audio**. |
| B7 | Turn the car radio OFF, get out. | Stays off on foot. |
| B8 | Walk through a cutscene / mission start, a loading screen, die/respawn. | Radio pauses like the game's; comes back afterwards (unless you turned it off). |
| B9 | Change the game's radio volume in the settings on foot. | Volume follows. |
| B10 | Keyboard+mouse and controller: try B3 with both. | Wheel works with both. |

**What to send for B:** the lines starting with `portable radio:` and `probe:`. In particular:

- `portable radio: AUDIO::_TURN_PLAYER_RADIO_ON(true) attempt 1/4 returned true` followed by
  `activating -> active` means the game accepted it.
- `the game switched the radio back off` or `activation attempts had no effect` means the game blocks the
  on-foot radio without headphones in this build. The mod then stops trying. It does not fight the game
  and changes nothing else. Please report this: it means V1 needs another way (see
  [RESEARCH-V1.md](RESEARCH-V1.md#headphones)).

## C. YouTube station

Put one public playlist in `plugins\ghostys-music\youtube.txt` first, e.g. `Chill=https://www.youtube.com/playlist?list=...`.

| # | Do | Expect | Log |
|---|----|--------|-----|
| C1 | First start with a playlist. | Tools download once (~270 MB in total). | `downloading yt-dlp` / `deno` / `ffmpeg`, then `ready` |
| C2 | In a car, open the wheel. | A station named **Ghostys YouTube Radio** in WKTT's place, with the ghost tile. | — |
| C3 | Pick it. | Music from your playlist within a few seconds. **The game's WKTT/clone audio must not play underneath.** | `youtube_station now audible`, `vehicle radio muted under the YouTube station (ok)` |
| C4 | END / HOME (controller: hold RT, press B / X). | Next / previous song. | `now playing ...` |
| C5 | PGDN / PGUP. | Next / previous playlist (with 2+ playlists; "Random Mix" too). | `playlist ...` |
| C6 | ] / [ | YouTube volume up / down. | `youtube station: volume NN` |
| C7 | Get out of the car with the YouTube station on. | Keeps playing on foot (needs B2 to work). | — |
| C8 | Pick a normal station. | YouTube stops, the game station plays, **no overlap**. | `youtube_station suspended for native_radio` |
| C9 | Back to the YouTube station after a minute. | It "broadcast" meanwhile: you join later in the song or a later song. | — |
| C10 | Pause menu / alt-tab / loading screen. | YouTube audio stops within half a second and resumes after. | — |
| C11 | Radio OFF. | Silence. | `released` |

If C3 plays the game's own WKTT audio under the music, please report it. It means VISE's cloned station
isn't silent on your runner.

## D. Clean removal

| # | Do | Expect |
|---|----|--------|
| D1 | Run the installer, choose Uninstall. Start the game. | Game as before; WKTT back on the wheel. No mod files left except the settings folder (if you kept it). |
| D2 | Load a save that was made while the YouTube station played. | Loads normally. |

## E. Other mods

| # | Do | Expect |
|---|----|--------|
| E1 | With Menyoo (or your trainer) loaded, repeat B2 and C3. | Both work; no crash. |
| E2 | Larp + `vise-mnk.asi`: if controller combos fire from the keyboard, rename `vise-mnk.asi` to `vise-mnk.asi.off`. | — |

## Optional: Windows self-test (no game needed)

`selftest\Run-Selftest.cmd` in the zip checks the Windows parts of the mod on your PC: files with
non-English names, starting helper programs, the sound device, controller support, and the plugin loading
the way VISE loads it, with a simulated game. It writes `selftest\selftest-result.txt`. This is the part I
could not run myself, because the build machine has no Windows.
