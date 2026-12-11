# Install (Windows)

## You need

- GTA VI **1.0.2.1** on a PC runner that VISE supports (Larp / CNF-Larp, LARPSLOP, VIctory, ReVIctory, Vesper).
- **VISE** installed in the runner folder: `vise_core.dll`, `xinput1_4.dll` and a `plugins` folder next to the
  runner `.exe` (https://github.com/letilav0/VISE/releases). VISE's **Luau plugin** (`plugins\vise-luau.asi`,
  part of VISE) is needed to put the YouTube station on the radio wheel.
- Internet the first time the YouTube station plays (it downloads yt-dlp, deno and ffmpeg, about 270 MB, once).

## Installer

1. Unzip `Ghostys-Music-Mod-<version>.zip` anywhere.
2. Close the game. Double-click `Install-Ghostys-Music-Mod.cmd` and choose **[1] Install / update**.
3. Drag your runner folder into the window and press Enter. Both the root (for example `Larp\`) and the folder
   holding the `.exe` (`Larp\bin\`) work.

Updating works the same way. Your `ghostys-music.ini` and `youtube.txt` are kept.
Without questions: `Install-Ghostys-Music-Mod.cmd /install "D:\Games\Larp"`.

## By hand

Copy the `plugins` and `scripts` folders from the zip into the runner folder (the one with `vise_core.dll`),
merging with the folders already there:

```
<runner>\plugins\ghostys-music.asi
<runner>\plugins\ghostys-music\ghostys-music.ini
<runner>\plugins\ghostys-music\youtube.txt
<runner>\scripts\ghostys_music_station.luau
<runner>\scripts\ghostys_music\station_tile.png
```

If your `vise.ini` sets a different `scripts_dir`, copy the `scripts` files there and set `[handshake]
scripts_dir=` in `ghostys-music.ini` to the same folder.

## Playlists

Edit `plugins\ghostys-music\youtube.txt`, one playlist per line:

```
Chill=https://www.youtube.com/playlist?list=PL...
Road trip=https://music.youtube.com/playlist?list=PL...
```

This is the same format as YT Playlist Radio, so an existing `youtube.txt` can be copied over. Changes are picked
up while the game runs (within about 5 seconds).

## Uninstall

Run the installer and choose **[2] Uninstall** (it asks before deleting your settings and song cache), or delete:
`plugins\ghostys-music.asi`, `plugins\ghostys-music\`, `scripts\ghostys_music_station.luau`,
`scripts\ghostys_music\` and `scripts\.data\ghostys_music_station.json`.
The mod changes no game files and nothing in your saves. Everything happens in memory while the game runs.

## Other mods

- **Menyoo / trainers**: no shared files or hooks. The mod only reads radio state and calls the game's own
  radio functions.
- **GTA6 Custom Radio / YT Playlist Radio** (`gta6-custom-radio.asi`): can be installed at the same time, but
  then two custom stations are on the wheel. The log notes it. You don't need it for Ghostys Music Mod.
- **Larp + `vise-mnk.asi`**: if controller combos fire from the keyboard or buttons act strangely, rename
  `plugins\vise-mnk.asi` to `vise-mnk.asi.off` (Larp has its own keyboard/mouse controls).
