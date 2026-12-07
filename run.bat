@echo off
REM Double-click this file to start Mini-Obsidian.
REM The first run builds the app, then your browser opens on the note page.
cd /d "%~dp0"

REM Visual Studio puts the exe in build\Release; MinGW puts it in build.
set "APP=build\Release\mini_obsidian.exe"
if not exist "%APP%" set "APP=build\mini_obsidian.exe"

if not exist "%APP%" (
    echo Building Mini-Obsidian for the first time. This takes a few minutes...
    cmake -B build -S .
    cmake --build build --config Release
    if errorlevel 1 goto :failed
    set "APP=build\Release\mini_obsidian.exe"
    if not exist "%APP%" set "APP=build\mini_obsidian.exe"
)

start "Mini-Obsidian server" /min "%APP%"
timeout /t 3 >nul
start "" http://127.0.0.1:8080

echo.
echo Mini-Obsidian is running in your browser.
echo Keep the minimized "Mini-Obsidian server" window open while you use it.
echo Close that window when you are finished.
echo.
pause
exit /b 0

:failed
echo.
echo The build failed. Install CMake and Visual Studio (or MinGW) and try again.
pause
exit /b 1
