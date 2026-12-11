@echo off
rem Ghostys Music Mod - installer / uninstaller for Windows.
rem   Double-click it, or:  Install-Ghostys-Music-Mod.cmd /install "D:\Games\Larp"
rem                         Install-Ghostys-Music-Mod.cmd /uninstall "D:\Games\Larp"
rem It only copies this mod's own files into your runner folder. It never touches
rem the game's files, your saves, VISE or other mods.
setlocal EnableExtensions DisableDelayedExpansion
title Ghostys Music Mod

set "SRC=%~dp0"
if "%SRC:~-1%"=="\" set "SRC=%SRC:~0,-1%"
if not exist "%SRC%\plugins\ghostys-music.asi" (
    echo This file has to run from the unzipped Ghostys Music Mod folder
    echo ^(the one that also holds the "plugins" and "scripts" folders^).
    goto :fail
)

set "ACTION="
set "TARGET="
set "QUIET="
if /i "%~1"=="/install" (
    set "ACTION=install"
    set "TARGET=%~2"
    set "QUIET=1"
)
if /i "%~1"=="/uninstall" (
    set "ACTION=uninstall"
    set "TARGET=%~2"
    set "QUIET=1"
)
if not defined ACTION if not "%~1"=="" (
    rem A folder dropped onto the installer.
    set "ACTION=install"
    set "TARGET=%~1"
)

if defined ACTION goto :ask_target
echo.
echo   Ghostys Music Mod
echo   -----------------
echo   [1] Install / update
echo   [2] Uninstall
echo.
choice /c 12 /n /m "Choose 1 or 2: "
if errorlevel 2 (set "ACTION=uninstall") else (set "ACTION=install")

:ask_target
if defined TARGET goto :check_target
echo.
echo Drag your runner folder into this window and press Enter.
echo ^(The folder with your runner .exe, vise_core.dll and the "plugins" folder; for Larp that is Larp\bin.^)
set /p "TARGET=> "
if not defined TARGET goto :ask_target

:check_target
set "TARGET=%TARGET:"=%"
if "%TARGET:~-1%"=="\" set "TARGET=%TARGET:~0,-1%"
if exist "%TARGET%\bin\plugins\" set "TARGET=%TARGET%\bin"
if exist "%TARGET%\bin\vise_core.dll" set "TARGET=%TARGET%\bin"
if exist "%TARGET%\vise_core.dll" goto :have_target
if exist "%TARGET%\plugins\" goto :have_target
echo.
echo VISE was not found in "%TARGET%".
echo Install VISE first ^(https://github.com/letilav0/VISE/releases^), then pick the folder that has
echo vise_core.dll and the "plugins" folder.
if defined QUIET goto :fail
set "TARGET="
goto :ask_target

:have_target
if /i "%ACTION%"=="uninstall" goto :uninstall

rem ---------------------------------------------------------------- install
echo.
echo Installing into "%TARGET%" ...
if not exist "%TARGET%\plugins\ghostys-music\" mkdir "%TARGET%\plugins\ghostys-music" || goto :fail
if not exist "%TARGET%\scripts\ghostys_music\" mkdir "%TARGET%\scripts\ghostys_music" || goto :fail

copy /y "%SRC%\plugins\ghostys-music.asi" "%TARGET%\plugins\" >nul || goto :locked
copy /y "%SRC%\scripts\ghostys_music_station.luau" "%TARGET%\scripts\" >nul || goto :locked
copy /y "%SRC%\scripts\ghostys_music\station_tile.png" "%TARGET%\scripts\ghostys_music\" >nul || goto :locked
copy /y "%SRC%\plugins\ghostys-music\README.txt" "%TARGET%\plugins\ghostys-music\" >nul
copy /y "%SRC%\plugins\ghostys-music\THIRD-PARTY-NOTICES.txt" "%TARGET%\plugins\ghostys-music\" >nul

rem Your own settings and playlists are kept on update.
if not exist "%TARGET%\plugins\ghostys-music\ghostys-music.ini" copy "%SRC%\plugins\ghostys-music\ghostys-music.ini" "%TARGET%\plugins\ghostys-music\" >nul
if not exist "%TARGET%\plugins\ghostys-music\youtube.txt" copy "%SRC%\plugins\ghostys-music\youtube.txt" "%TARGET%\plugins\ghostys-music\" >nul

echo Done.
echo.
echo   Settings:   "%TARGET%\plugins\ghostys-music\ghostys-music.ini"
echo   Playlists:  "%TARGET%\plugins\ghostys-music\youtube.txt"   ^(Name=playlist link, one per line^)
echo   Log:        "%TARGET%\plugins\ghostys-music\ghostys-music.log"   ^(after the first start^)
if exist "%TARGET%\plugins\gta6-custom-radio.asi" (
    echo.
    echo NOTE: GTA6 Custom Radio ^(gta6-custom-radio.asi^) is also installed. Both mods add a station to
    echo the radio wheel. They are separate mods; if you see two custom stations, that is why.
)
if exist "%TARGET%\plugins\vise-luau.asi" goto :ok_luau
echo.
echo NOTE: plugins\vise-luau.asi was not found. VISE's Luau plugin is needed to put the YouTube
echo station on the radio wheel. The portable radio works without it.
:ok_luau
goto :done

rem ---------------------------------------------------------------- uninstall
:uninstall
echo.
echo Removing Ghostys Music Mod from "%TARGET%" ...
if exist "%TARGET%\plugins\ghostys-music.asi" del /f /q "%TARGET%\plugins\ghostys-music.asi" || goto :locked
if exist "%TARGET%\scripts\ghostys_music_station.luau" del /f /q "%TARGET%\scripts\ghostys_music_station.luau"
if exist "%TARGET%\scripts\.data\ghostys_music_station.json" del /f /q "%TARGET%\scripts\.data\ghostys_music_station.json"
if exist "%TARGET%\scripts\ghostys_music\" rd /s /q "%TARGET%\scripts\ghostys_music"
if not exist "%TARGET%\plugins\ghostys-music\" goto :removed
if defined QUIET (
    echo Kept your settings, playlists and song cache in "%TARGET%\plugins\ghostys-music".
    goto :removed
)
echo.
choice /c YN /m "Also delete your settings, playlists, downloaded tools and song cache (plugins\ghostys-music)"
if errorlevel 2 goto :removed
rd /s /q "%TARGET%\plugins\ghostys-music"
:removed
echo Done. Nothing else was changed.
goto :done

:locked
echo.
echo Could not write to the plugins folder. Close the game first, then run this again.
goto :fail

:fail
echo.
echo Nothing more was changed.
if not defined QUIET pause
exit /b 1

:done
echo.
if not defined QUIET pause
exit /b 0
