# Ghostys Music Mod

Radio and music upgrades for **GTA VI 1.0.2.1** on PC runners with [VISE](https://github.com/letilav0/VISE).

| Milestone | What | Status |
|---|---|---|
| **V1 — Portable Radio** | Native radio outside vehicles without headphones; YouTube playlists as a station on the native wheel | **Implemented, test build `1.0.0-alpha.1`; not yet run in game** |
| V2 — Cellphone Music App | On-demand native songs + YouTube in a phone app | Research only ([roadmap](docs/V2-V3-ROADMAP.md)); not authorized |
| V3 — Unified release | One download, install, config and audio system | Research only; V1 is built for it |

## V1 at a glance

- **Portable radio:** whatever you were listening to in a vehicle keeps playing when you get out. You
  don't buy, equip or wear headphones, and nothing is bought, worn or saved. The game's own wheel, stations,
  volume and **OFF** stay in charge. If you turn the radio off, the mod leaves it off.
- **YouTube station on the native wheel:** "Ghostys YouTube Radio", in a car or on foot. Playlists go in
  `youtube.txt` (`Name=URL`, the same format as YT Playlist Radio). There's no external player window and no
  custom wheel. It plays like a live station, with next/previous song and playlist, volume, keyboard and
  controller.
- **No overlapping audio:** one audible source at a time, and the vehicle's game radio is muted under the
  YouTube station.
- **Clean:** no game files or saves touched, no copyrighted music included, and helper tools are downloaded
  from their official releases on first use. The uninstaller removes everything.

Install: [docs/INSTALL.md](docs/INSTALL.md) · In-game test checklist: [docs/TESTING.md](docs/TESTING.md) ·
How it works: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) · Research and licensing:
[docs/RESEARCH-V1.md](docs/RESEARCH-V1.md)

## What is verified and what is not

Verified without the game:
- 41 unit/integration tests plus a test that loads the real plugin through VISE's plugin ABI with a simulated
  game. They pass on Linux, including under AddressSanitizer, UBSan and ThreadSanitizer.
- The Windows `.asi` cross-compiles with no warnings, exports only `vise_plugin_init` / `vise_plugin_shutdown`,
  and needs no extra DLLs.
- The Luau companion type-checks in strict mode against VISE's API declarations.
- The tool download URLs resolve.

**Not verified (needs the game):**
- Whether the game keeps the radio on, on foot, without the headphones item, and whether the wheel opens on foot.
- Whether VISE's `radio.station_add` works on your runner (VISE marks it "not yet run in game").
- Everything audible.
- The Windows self-test has not been run either; run `selftest\Run-Selftest.cmd` or the CI job below.

## Known limitations

- VISE places the YouTube station in **WKTT's** wheel slot, so WKTT isn't available while the companion script is
  installed.
- The wheel shows the station name, not the current song (that needs game hooks; out of scope for V1).
- If the game blocks the on-foot radio without headphones, V1's portable radio reports it and stops. A
  reverse-engineered hook would be needed (see [RESEARCH-V1.md](docs/RESEARCH-V1.md#headphones)).

## Building

The release is built on Linux with MinGW-w64 (no Windows needed), or by GitHub Actions:

```sh
tools/package.sh          # tests, Windows .asi, dist/Ghostys-Music-Mod-<version>.zip
```

`.github/workflows/build.yml` builds the zip, then **runs the Windows self-test on a real Windows machine**
(`windows-latest`) once the repository is on GitHub.

## Credits

- [VISE](https://github.com/letilav0/VISE) by letilav0 (MIT): script extender and SDK.
- The `youtube.txt` format comes from YT Playlist Radio (dkznnsx), GTA6 Custom Radio (kunaiss) and GTA6-FM
  (mastersword64). No code from those projects is used (they publish no license for reuse). See
  [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt).

No license has been chosen for this repository yet. That's up to the owner.
