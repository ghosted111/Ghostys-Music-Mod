# Changelog

## 1.0.0-alpha.1 (V1 "Portable Radio", test build, not yet run in game)

- Portable radio: the native radio continues on foot after leaving a vehicle, without the headphones item;
  the native wheel, stations, volume and OFF are kept; bounded, non-fighting activation with revert detection;
  respects OFF; suspends in cutscenes/fades/death; restores on unload; `observe_only` research mode.
- YouTube station on the native radio wheel (VISE Luau companion), playable in vehicles and on foot;
  `youtube.txt` format compatible with YT Playlist Radio; live "broadcast" schedule; Random Mix;
  song cache; next/previous song and playlist, volume; keyboard and controller.
- Overlap prevention: one audible source at a time; the vehicle radio is muted under the YouTube station.
- One settings file, one log with a radio diagnostics probe.
- Windows installer/uninstaller and an optional Windows self-test.
