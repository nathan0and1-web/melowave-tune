@echo off
REM ============================================================
REM  MeloWave Tune - Windows installer
REM  Copies the VST3 plugin into the standard VST3 folder.
REM  Run this file from the unzipped release folder
REM  (next to "MeloWave Tune.vst3").
REM ============================================================

setlocal

REM --- Request administrator rights (needed for Program Files) ---
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Requesting administrator rights...
    powershell -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

set "SRC=%~dp0"
set "DEST=%CommonProgramFiles%\VST3"

if not exist "%SRC%MeloWave Tune.vst3" (
    echo ERROR: "MeloWave Tune.vst3" was not found next to this installer.
    echo Please unzip the release archive first, then run this file
    echo from inside the unzipped folder.
    pause
    exit /b 1
)

echo Installing MeloWave Tune to "%DEST%" ...
if not exist "%DEST%" mkdir "%DEST%"

xcopy "%SRC%MeloWave Tune.vst3" "%DEST%\MeloWave Tune.vst3\" /E /I /Y /Q
if %errorlevel% neq 0 (
    echo ERROR: could not copy the plugin.
    pause
    exit /b 1
)

echo.
echo Done! MeloWave Tune is installed.
echo Open your DAW and rescan your plugins:
echo   FL Studio : Options ^> Manage plugins ^> Find more plugins
echo   Ableton   : Preferences ^> Plug-ins ^> Rescan
echo   Cubase    : Studio ^> VST Plug-in Manager ^> Rescan
echo The plugin appears as "MeloWave Tune" (MeloWave Studio).
echo 14-day free trial included - no key needed to try it.
echo.
pause
