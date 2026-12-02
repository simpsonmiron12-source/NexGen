@echo off
REM ==========================================================================
REM  NexGen - BUILD EVERYTHING in one go:
REM    1. Windows VST3 + standalone app (+ tests)
REM    2. Windows installer  (NexGen-x.x.x-Windows-Setup.exe)
REM    3. Mac build in the cloud (VST3 + AU + app + .pkg installer) - waits for it
REM    4. Everything collected in  dist\Release\NexGen-x.x.x\
REM ==========================================================================
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0.."

set "VERSION="
for /f "tokens=4 delims=( " %%v in ('findstr /r /c:"^project(NexGen VERSION" CMakeLists.txt') do set "VERSION=%%v"
if not defined VERSION set "VERSION=0.0.0"
set "OUT=dist\Release\NexGen-%VERSION%"
set "WIN_OK=0" & set "INST_OK=0" & set "MAC_OK=0"

echo ############################################################
echo   NexGen %VERSION% by OCR Audio - BUILD EVERYTHING
echo ############################################################
echo.
findstr /c:"publicKeyModulusHex  = \"\"" Source\ocr_licensing\LicenseServerConfig.h >nul 2>&1
if not errorlevel 1 (
    echo [!] LICENSING IS OFF: Source\ocr_licensing\LicenseServerConfig.h is still the empty placeholder.
    echo     This build will be an unlocked DEVELOPER BUILD with no trial. In NexGen-Builder.bat click
    echo     LICENSE SETUP and press APPLY TO NEXGEN, then build again. ^(Use "Build DEV" for unlocked builds.^)
    echo.
)

REM ---------------------------------------------------------------- 1. Windows
echo ===== STEP 1/4: Windows plugin + app =====
call "%~dp0build-windows.bat" release
if errorlevel 1 (
    echo.
    echo [X] Windows build failed - fix the first error above, then run BUILD EVERYTHING again.
    exit /b 1
)
set "WIN_OK=1"

REM ---------------------------------------------------------------- 2. Installer
echo.
echo ===== STEP 2/4: Windows installer =====
call "%~dp0build-installer-windows.bat"
if errorlevel 1 (
    echo [!] Windows installer skipped - see the message above. Continuing with the Mac build.
) else (
    set "INST_OK=1"
)

REM ---------------------------------------------------------------- 3. Mac (cloud)
echo.
echo ===== STEP 3/4: Mac build in the cloud (universal: Apple Silicon + Intel) =====
call "%~dp0cloud-env.bat"
if errorlevel 1 (
    echo [!] Mac skipped - in the builder click MAC ^> "1. Connect GitHub" once.
    goto :collect
)
git remote get-url origin 2>nul | findstr /i /c:"github.com/%REPO%" >nul
if errorlevel 1 (
    echo [!] Mac skipped - this project isn't connected to %REPO% yet. Click "1. Connect GitHub" once.
    goto :collect
)
call "%~dp0cloud-upload-bank.bat"
if errorlevel 1 (echo [!] Mac skipped - the sound bank upload failed. & goto :collect)
call "%~dp0cloud-push.bat"
if errorlevel 1 (echo [!] Mac skipped - the code upload failed. & goto :collect)

for /f "delims=" %%s in ('git rev-parse HEAD') do set "SHA=%%s"
gh workflow run build.yml --repo %REPO% --ref main -f flavor=release
if errorlevel 1 (echo [!] Mac skipped - couldn't start the cloud build. & goto :collect)
set "RUN="
for /l %%i in (1,1,15) do if not defined RUN (
    ping -n 5 127.0.0.1 >nul
    for /f "delims=" %%r in ('gh run list --repo %REPO% --workflow build.yml --commit !SHA! --limit 1 --json databaseId --jq ".[0].databaseId" 2^>nul') do set "RUN=%%r"
)
if not defined RUN (
    echo [!] Mac: couldn't find the cloud build. Use "3. Check cloud status" in a minute.
    goto :collect
)

echo Cloud build #!RUN! started - about 15-25 minutes. Live: https://github.com/%REPO%/actions/runs/!RUN!
gh run watch !RUN! --repo %REPO% --interval 30 --exit-status
if errorlevel 1 (
    echo [!] The cloud build reported a problem. Downloading whatever finished...
)
if exist dist\Cloud rmdir /s /q dist\Cloud
mkdir dist\Cloud
gh run download !RUN! --repo %REPO% -D dist\Cloud
if exist "dist\Cloud\NexGen-Installer-macOS" set "MAC_OK=1"

REM ---------------------------------------------------------------- 4. Collect
:collect
echo.
echo ===== STEP 4/4: Collecting everything =====
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"

if exist "dist\Installers\NexGen-%VERSION%-Windows-Setup.exe" copy /y "dist\Installers\NexGen-%VERSION%-Windows-Setup.exe" "%OUT%\" >nul
if "%WIN_OK%"=="1" powershell -NoProfile -Command "Compress-Archive -Path 'dist\Windows\*' -DestinationPath '%OUT%\NexGen-%VERSION%-Windows-plugin.zip' -Force"
if exist "dist\Cloud\NexGen-Installer-macOS" copy /y "dist\Cloud\NexGen-Installer-macOS\*.pkg" "%OUT%\" >nul
if exist "dist\Cloud\NexGen-macOS\NexGen-macOS.zip" copy /y "dist\Cloud\NexGen-macOS\NexGen-macOS.zip" "%OUT%\NexGen-%VERSION%-macOS-plugin.zip" >nul
copy /y "installer\HOW TO INSTALL - Mac.txt" "%OUT%\" >nul
copy /y "installer\HOW TO INSTALL - Windows.txt" "%OUT%\" >nul

echo.
echo ############################################################
echo   DONE - everything is in %OUT%
echo ############################################################
if "%WIN_OK%"=="1"  (echo   [OK] Windows plugin + app) else (echo   [X]  Windows plugin)
if "%INST_OK%"=="1" (echo   [OK] Windows installer  NexGen-%VERSION%-Windows-Setup.exe) else (echo   [!]  Windows installer not built)
if "%MAC_OK%"=="1"  (echo   [OK] Mac installer      NexGen-%VERSION%-macOS.pkg) else (echo   [!]  Mac installer not built - see STEP 3 above)
echo.
dir /b "%OUT%"
start "" explorer "%OUT%"
exit /b 0
