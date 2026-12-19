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

set "URL=http://127.0.0.1:8080/"
start "Mini-Obsidian server" /min "%APP%" --no-browser

echo Waiting for Mini-Obsidian to start...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$deadline = (Get-Date).AddSeconds(30); do { try { $response = Invoke-WebRequest -Uri '%URL%' -UseBasicParsing -TimeoutSec 2; if ($response.StatusCode -eq 200) { exit 0 } } catch {}; Start-Sleep -Milliseconds 250 } while ((Get-Date) -lt $deadline); exit 1"
if errorlevel 1 goto :not_ready

REM Launch a real browser executable so an installed web app cannot take over.
REM Prefer Zen for this setup, then Chrome, then Edge.
set "BROWSER="
set "BROWSER_SWITCH=--new-window"
if exist "%ProgramFiles%\Zen Browser\zen.exe" (
    set "BROWSER=%ProgramFiles%\Zen Browser\zen.exe"
    set "BROWSER_SWITCH=-new-window"
)
if not defined BROWSER if exist "%LOCALAPPDATA%\Programs\Zen Browser\zen.exe" (
    set "BROWSER=%LOCALAPPDATA%\Programs\Zen Browser\zen.exe"
    set "BROWSER_SWITCH=-new-window"
)
if not defined BROWSER if exist "%ProgramFiles%\Google\Chrome\Application\chrome.exe" set "BROWSER=%ProgramFiles%\Google\Chrome\Application\chrome.exe"
if not defined BROWSER if exist "%ProgramFiles(x86)%\Google\Chrome\Application\chrome.exe" set "BROWSER=%ProgramFiles(x86)%\Google\Chrome\Application\chrome.exe"
if not defined BROWSER if exist "%LOCALAPPDATA%\Google\Chrome\Application\chrome.exe" set "BROWSER=%LOCALAPPDATA%\Google\Chrome\Application\chrome.exe"
if not defined BROWSER if exist "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" set "BROWSER=%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"
if not defined BROWSER if exist "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" set "BROWSER=%ProgramFiles%\Microsoft\Edge\Application\msedge.exe"

if defined BROWSER (
    start "" "%BROWSER%" %BROWSER_SWITCH% "%URL%"
) else (
    start "" "%URL%"
)

echo.
echo Mini-Obsidian is open in your web browser.
echo Keep the minimized "Mini-Obsidian server" window open while you use it.
echo Close that window when you are finished.
exit /b 0

:not_ready
echo.
echo Mini-Obsidian did not start on http://127.0.0.1:8080/ within 30 seconds.
echo Check the minimized server window for an error.
pause
exit /b 1

:failed
echo.
echo The build failed. Install CMake and Visual Studio (or MinGW) and try again.
pause
exit /b 1
