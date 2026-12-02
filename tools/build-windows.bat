@echo off
REM ==========================================================================
REM  NexGen - Windows build (VST3 + Standalone, sound bank compiled in)
REM  Usage:  tools\build-windows.bat dev       DEVELOPER build - unlocked forever, no licensing
REM          tools\build-windows.bat release   RELEASE build   - 30-day trial + OCR Audio license
REM          tools\build-windows.bat clean     delete build folders
REM ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0.."

if /I "%~1"=="clean" (
    echo Removing build and dist folders...
    for %%d in (build-dev build-release) do if exist %%d rmdir /s /q %%d
    if exist dist\Windows rmdir /s /q dist\Windows
    if exist dist\Windows-DEV rmdir /s /q dist\Windows-DEV
    echo Clean done.
    exit /b 0
)

set "FLAVOR=dev"
if /I "%~1"=="release" set "FLAVOR=release"
if /I "%FLAVOR%"=="dev" (
    set "BUILD=build-dev"
    set "DEVFLAG=ON"
    set "OUT=dist\Windows-DEV"
    set "LABEL=DEVELOPER build - unlocked forever, no licensing"
) else (
    set "BUILD=build-release"
    set "DEVFLAG=OFF"
    set "OUT=dist\Windows"
    set "LABEL=RELEASE build - 30-day trial + OCR Audio license"
)

echo ============================================================
echo   NexGen Windows build
echo   %LABEL%
echo ============================================================

call "%~dp0check-tools.bat" quiet
if errorlevel 1 exit /b 1

if /I "%FLAVOR%"=="release" (
    findstr /c:"publicKeyModulusHex  = \"\"" Source\ocr_licensing\LicenseServerConfig.h >nul 2>&1
    if not errorlevel 1 (
        echo.
        echo [!] Licensing isn't set up yet ^(LICENSE SETUP ^> APPLY TO NEXGEN^), so this release build
        echo     will run unlocked like a developer build.
    )
)

dir /b /s BankSource\*.wav BankSource\*.aif BankSource\*.aiff BankSource\*.flac >nul 2>&1
if errorlevel 1 (
    echo.
    echo [!] No sound bank selected - the plugin will have no sounds.
    echo     In the builder: SOUND BANK ^> Select bank folder, then build again.
)

echo.
echo [1/3] Configuring (first run downloads JUCE, this takes a few minutes)...
cmake -S . -B %BUILD% -A x64 -Wno-dev -DNEXGEN_DEVELOPER_BUILD=%DEVFLAG%
if errorlevel 1 goto :fail

echo.
echo [2/3] Compiling + packing the sound bank...
cmake --build %BUILD% --config Release --parallel
if errorlevel 1 goto :fail

echo.
echo [3/3] Copying results to %OUT% ...
set "ART=%BUILD%\NexGen_artefacts\Release"
if not exist %OUT% mkdir %OUT%
if exist "%OUT%\NexGen.vst3" rmdir /s /q "%OUT%\NexGen.vst3"
robocopy "%ART%\VST3\NexGen.vst3" "%OUT%\NexGen.vst3" /E /NFL /NDL /NJH /NJS >nul
if errorlevel 8 goto :fail
copy /y "%ART%\Standalone\NexGen.exe" "%OUT%\NexGen.exe" >nul
if exist "%ART%\Standalone\NexGen.ngbank" copy /y "%ART%\Standalone\NexGen.ngbank" "%OUT%\NexGen.ngbank" >nul
echo %OUT%> dist\last-windows-build.txt

echo.
echo ============================================================
echo   BUILD OK  (%LABEL%)
echo   VST3:       %OUT%\NexGen.vst3   (sound bank inside)
echo   Standalone: %OUT%\NexGen.exe
echo   Use "Install into Windows" in the builder to install it.
echo ============================================================
exit /b 0

:fail
echo.
echo ************************************************************
echo   BUILD FAILED - scroll up for the first error message.
echo ************************************************************
exit /b 1
