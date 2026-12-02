@echo off
REM Downloads the newest successful cloud build into dist\Cloud and puts the install instructions next to it.
setlocal EnableExtensions
cd /d "%~dp0.."
call "%~dp0cloud-env.bat" || exit /b 1

set "RUN="
for /f "delims=" %%i in ('gh run list --repo %REPO% --workflow build.yml --status success --limit 1 --json databaseId --jq ".[0].databaseId"') do set "RUN=%%i"
if not defined RUN (
    echo [X] No finished successful cloud build yet. Check status and try again in a few minutes.
    exit /b 1
)

echo Downloading build #%RUN% from %REPO% ...
if exist dist\Cloud rmdir /s /q dist\Cloud
mkdir dist\Cloud
gh run download %RUN% --repo %REPO% -D dist\Cloud
if errorlevel 1 (echo [X] Download failed. & exit /b 1)

echo Unpacking the Windows build...
if exist "dist\Cloud\NexGen-Windows\NexGen-Windows.zip" powershell -NoProfile -Command "Expand-Archive -LiteralPath 'dist\Cloud\NexGen-Windows\NexGen-Windows.zip' -DestinationPath 'dist\Cloud\NexGen-Windows' -Force"
REM The Mac zip stays zipped on purpose: unzipping Mac plugins on Windows breaks them.
copy /y "installer\HOW TO INSTALL - Mac.txt" "dist\Cloud\" >nul
copy /y "installer\HOW TO INSTALL - Windows.txt" "dist\Cloud\" >nul

echo.
echo ============================================================
echo   Downloaded to dist\Cloud
echo.
echo   MAC (one download for Apple Silicon AND Intel):
echo     Installer: dist\Cloud\NexGen-Installer-macOS\NexGen-x.x.x-macOS.pkg
echo     Zip:       dist\Cloud\NexGen-macOS\NexGen-macOS.zip
echo     Read:      "HOW TO INSTALL - Mac.txt"
echo.
echo   WINDOWS:
echo     Installer: dist\Cloud\NexGen-Installer-Windows\NexGen-x.x.x-Windows-Setup.exe
echo     Read:      "HOW TO INSTALL - Windows.txt"
echo ============================================================
start "" explorer "dist\Cloud"
exit /b 0
