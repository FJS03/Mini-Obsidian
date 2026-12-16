@echo off
REM Builds dist\MiniObsidian-Setup.exe from the Release build.
REM Needs: a Release build (cmake --build build --config Release) and makensis.
REM
REM makensis is not part of Windows. Install NSIS (https://nsis.sourceforge.io)
REM and either add it to PATH or set MAKENSIS to the full path of makensis.exe.

cd /d "%~dp0.."

if not exist "build\Release\mini_obsidian.exe" (
    echo Release build not found. Run this first:
    echo   cmake -B build -S . ^&^& cmake --build build --config Release
    exit /b 1
)

set "MK="
if defined MAKENSIS set "MK=%MAKENSIS%"
if not defined MK for %%I in (makensis.exe) do if not "%%~$PATH:I"=="" set "MK=%%~$PATH:I"

if not defined MK (
    echo makensis.exe not found.
    echo Install NSIS from https://nsis.sourceforge.io and run this again,
    echo or set MAKENSIS to the full path of makensis.exe.
    exit /b 1
)

if not exist dist mkdir dist

"%MK%" /V2 /DPROJECT="%CD%" /DOUTDIR="%CD%\dist" "installer\MiniObsidian.nsi"
if errorlevel 1 exit /b 1

echo.
echo Built: dist\MiniObsidian-Setup.exe
