#!/usr/bin/env bash
# Builds the Windows release zip from Linux (MinGW-w64 cross compiler):
#   tools/package.sh            -> dist/Ghostys-Music-Mod-<version>.zip
# Needs: cmake, ninja, g++ (host tool), x86_64-w64-mingw32-g++-posix, python3, zip.
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD
VERSION=$(tr -d ' \r\n' < VERSION)
NAME="Ghostys-Music-Mod-$VERSION"
STAGE="$ROOT/dist/$NAME"

# Host build: the default-settings writer (and the tests, run first).
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build
(cd build && ctest --output-on-failure)

# Windows build: the plugin and the Windows self-test programs.
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake -DGMM_BUILD_TESTS=ON >/dev/null
cmake --build build-win

rm -rf "$STAGE" "$ROOT/dist/$NAME.zip"
mkdir -p "$STAGE/plugins/ghostys-music" "$STAGE/scripts/ghostys_music" "$STAGE/selftest"

crlf() { sed -e 's/\r$//' -e 's/$/\r/' "$1" > "$2"; }
subst() { sed -e "s/@VERSION@/$VERSION/g" "$1"; }

cp build-win/modules/ghostys-music.asi "$STAGE/plugins/"
build/gmm_defaults "$STAGE/plugins/ghostys-music"
subst package/README.txt > "$STAGE/README.tmp" && crlf "$STAGE/README.tmp" "$STAGE/README.txt" && rm "$STAGE/README.tmp"
cp "$STAGE/README.txt" "$STAGE/plugins/ghostys-music/README.txt"
crlf THIRD-PARTY-NOTICES.txt "$STAGE/plugins/ghostys-music/THIRD-PARTY-NOTICES.txt"
crlf docs/TESTING.md "$STAGE/TESTING.txt"
crlf package/Install-Ghostys-Music-Mod.cmd "$STAGE/Install-Ghostys-Music-Mod.cmd"
cp scripts/ghostys_music_station.luau "$STAGE/scripts/"
python3 tools/make_tile.py "$STAGE/scripts/ghostys_music/station_tile.png"
cp build-win/tests/gmm_win_platform_test.exe build-win/tests/gmm_plugin_host_test.exe "$STAGE/selftest/"
crlf package/selftest/Run-Selftest.cmd "$STAGE/selftest/Run-Selftest.cmd"

# Exports check: exactly the two VISE entry points.
exports=$(x86_64-w64-mingw32-objdump -p "$STAGE/plugins/ghostys-music.asi" \
          | sed -n '/\[Ordinal\/Name Pointer\] Table/,/^$/p' | grep -oE 'vise_plugin_[a-z_]+' | sort | tr '\n' ' ')
[ "$exports" = "vise_plugin_init vise_plugin_shutdown " ] || { echo "unexpected exports: $exports"; exit 1; }

(cd "$ROOT/dist" && rm -f "$NAME.zip" && zip -qr -X "$NAME.zip" "$NAME")
(cd "$ROOT/dist" && sha256sum "$NAME.zip" > "$NAME.zip.sha256")
echo "built dist/$NAME.zip"
find "$STAGE" -type f | sed "s|$ROOT/dist/||" | sort
