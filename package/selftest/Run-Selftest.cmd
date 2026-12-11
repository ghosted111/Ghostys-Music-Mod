@echo off
rem Ghostys Music Mod - Windows self-test (optional). Runs without the game.
rem Checks the Windows parts of the mod on this PC: files, starting helper
rem programs, the sound device, controller support, and the plugin loading the
rem way VISE loads it (with a simulated game). Writes selftest-result.txt.
setlocal EnableExtensions
cd /d "%~dp0"
set "OUT=%~dp0selftest-result.txt"
echo Ghostys Music Mod self-test > "%OUT%"
ver >> "%OUT%"
echo. >> "%OUT%"
echo [1/2] Windows platform test ...
gmm_win_platform_test.exe >> "%OUT%" 2>&1
set "R1=%ERRORLEVEL%"
echo [2/2] Plugin load test (simulated game, about 10 seconds) ...
gmm_plugin_host_test.exe "..\plugins\ghostys-music.asi" >> "%OUT%" 2>&1
set "R2=%ERRORLEVEL%"
echo. >> "%OUT%"
echo platform=%R1% plugin=%R2% >> "%OUT%"
echo.
if "%R1%%R2%"=="00" (echo All checks PASSED.) else (echo Some checks FAILED. Please send selftest-result.txt.)
echo Result written to "%OUT%"
pause
