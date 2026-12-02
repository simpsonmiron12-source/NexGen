@echo off
REM Sends your latest code (and sound bank, if it changed) to GitHub and starts a cloud build:
REM macOS universal (Apple Silicon + Intel) + Windows + Linux, with installers.
REM Usage: cloud-build.bat release   (default - 30-day trial + OCR Audio license)
REM        cloud-build.bat dev       (unlocked developer build)
setlocal EnableExtensions
cd /d "%~dp0.."
call "%~dp0cloud-env.bat" || exit /b 1

set "FLAVOR=release"
if /I "%~1"=="dev" set "FLAVOR=dev"

git remote get-url origin 2>nul | findstr /i /c:"github.com/%REPO%" >nul
if errorlevel 1 (echo [X] This project isn't connected to %REPO% yet - click "1. Connect GitHub" first. & exit /b 1)

echo [1/3] Sound bank ...
call "%~dp0cloud-upload-bank.bat" || exit /b 1

echo.
echo [2/3] Uploading your code ...
call "%~dp0cloud-push.bat" || exit /b 1

echo.
echo [3/3] Starting a %FLAVOR% cloud build on %REPO% ...
gh workflow run build.yml --repo %REPO% --ref main -f flavor=%FLAVOR%
if errorlevel 1 (echo [X] Could not start the build - run "1. Connect GitHub" again (it adds the workflow permission). & exit /b 1)
ping -n 9 127.0.0.1 >nul
gh run list --repo %REPO% --workflow build.yml --limit 3
echo.
echo The Mac build takes about 15-25 minutes. Use "3. Check cloud status", then "4. Download builds + installers".
echo Watch it live: https://github.com/%REPO%/actions
exit /b 0
