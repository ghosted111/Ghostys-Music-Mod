Ghostys Music Mod @VERSION@ - V1 "Portable Radio" (TEST BUILD)
=============================================================

For GTA VI 1.0.2.1 on a PC runner with VISE (https://github.com/letilav0/VISE).

What it does
------------
* Portable radio: the game's own radio keeps playing when you get out of a vehicle,
  without buying, equipping or wearing headphones. You keep the game's own radio
  wheel, stations, volume and OFF. Nothing is bought, worn or saved.
* YouTube station: a station on the game's own radio wheel that plays your YouTube /
  YouTube Music playlists, in a car or on foot. Playlists go in
  plugins\ghostys-music\youtube.txt as  Name=playlist link  (one per line).

THIS IS A TEST BUILD. It has not been run in the game yet. Please follow
TESTING.txt and send back plugins\ghostys-music\ghostys-music.log.

Install
-------
Easiest: double-click Install-Ghostys-Music-Mod.cmd, choose [1], and drag your runner
folder in (the folder with vise_core.dll and "plugins"; for Larp that is Larp\bin).

By hand: copy the "plugins" and "scripts" folders from this zip into your runner
folder (merge with the existing folders). You should end up with:
    <runner>\plugins\ghostys-music.asi
    <runner>\plugins\ghostys-music\ghostys-music.ini
    <runner>\plugins\ghostys-music\youtube.txt
    <runner>\scripts\ghostys_music_station.luau
    <runner>\scripts\ghostys_music\station_tile.png

The first time the YouTube station plays, the mod downloads yt-dlp, deno and ffmpeg
from their official GitHub releases into plugins\ghostys-music\tools (about 280 MB
download). Set auto_download_tools=0 in the .ini to stop that (the YouTube station
then needs you to put yt-dlp.exe, deno.exe and ffmpeg.exe there yourself).

Default keys (change them in ghostys-music.ini)
------------------------------------------------
  F8           YouTube station on/off - only with activation=hotkey or both in the
               .ini (by default you pick the station on the radio wheel)
  END / HOME   next / previous song        (while the YouTube station plays)
  PGDN / PGUP  next / previous playlist    (while the YouTube station plays)
  ] / [        YouTube station volume up / down
  Controller:  hold RT + B next song, RT + X previous song (while it plays)

Uninstall
---------
Run Install-Ghostys-Music-Mod.cmd and choose [2], or delete
plugins\ghostys-music.asi, the plugins\ghostys-music folder,
scripts\ghostys_music_station.luau and the scripts\ghostys_music folder.
The mod changes no game files and no saves.

Known limits of this test build
-------------------------------
* Whether the game lets the radio play on foot without the headphones item could not
  be checked outside the game. If it does not, the log says "activation attempts had
  no effect" - please send the log.
* VISE puts the YouTube station in WKTT's place on the radio wheel, so WKTT is not on
  the wheel while scripts\ghostys_music_station.luau is installed. To get WKTT back,
  delete that file, set activation=hotkey in the .ini to use F8 instead, and restart.
* The wheel shows the station name, not the current song title.
* Larp: if controller buttons act strangely, rename plugins\vise-mnk.asi to
  vise-mnk.asi.off (VISE's keyboard-to-controller plugin; Larp has its own).

Optional: selftest\Run-Selftest.cmd checks the mod's Windows parts on your PC
without the game and writes selftest\selftest-result.txt.
