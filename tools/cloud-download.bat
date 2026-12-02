@echo off
REM Downloads the installers from the latest finished cloud build (GitHub release "build-release" or "build-dev")
REM into dist\Cloud, with the install instructions.
setlocal EnableExtensions
cd /d "%~dp0.."
call "%~dp0cloud-env.bat" || exit /b 1

REM which flavor finished last? (the run is named "NexGen release build" / "NexGen dev build")
set "TITLE="
for /f "delims=" %%t in ('gh run list --repo %REPO% --workflow build.yml --status success --limit 1 --json displayTitle --jq ".[0].displayTitle" 2^>nul') do set "TITLE=%%t"
if not defined TITLE (
    echo [X] No finished successful cloud build yet. Check status and try again in a few minutes.
    exit /b 1
)
set "TAG=build-release"
echo %TITLE% | findstr /i " dev " >nul && set "TAG=build-dev"

echo Downloading the installers from "%TAG%" on %REPO% ...
echo (the Mac .pkg and the Windows Setup.exe each contain the whole sound bank - this takes a few minutes)
if exist dist\Cloud rmdir /s /q dist\Cloud
mkdir dist\Cloud
gh release download %TAG% --repo %REPO% --dir dist\Cloud --clobber
if errorlevel 1 (echo [X] Download failed. & exit /b 1)

echo.
echo ============================================================
echo   Downloaded to dist\Cloud:
dir /b dist\Cloud
echo.
echo   MAC (one installer for Apple Silicon AND Intel):  NexGen-x.x.x-macOS.pkg
echo   WINDOWS:                                          NexGen-x.x.x-Windows-Setup.exe
echo   Read HOW-TO-INSTALL-Mac.txt / HOW-TO-INSTALL-Windows.txt
echo ============================================================
start "" explorer "dist\Cloud"
exit /b 0
