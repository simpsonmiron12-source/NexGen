@echo off
REM Makes the sound bank download that goes NEXT TO the installers (the installers carry plugins only):
REM   dist\SoundBank\NexGen-SoundBank-<version>.ngbank   + "HOW TO INSTALL THE SOUND BANK.txt"
REM The same file works on Mac and Windows. In NexGen: BANK > Install bank file (.ngbank)...
setlocal EnableExtensions
cd /d "%~dp0.."

call "%~dp0compile-bank.bat"
if errorlevel 1 (echo [X] The bank didn't compile - nothing exported. & exit /b 1)

set "VER="
for /f "tokens=4 delims=( " %%v in ('findstr /b /c:"project(NexGen VERSION" CMakeLists.txt') do set "VER=%%v"
if not defined VER set "VER=latest"

if not exist "dist\SoundBank" mkdir "dist\SoundBank"
set "OUT=dist\SoundBank\NexGen-SoundBank-%VER%.ngbank"
echo Copying the bank to %OUT% ...
copy /y "build-dev\NexGen.ngbank" "%OUT%" >nul
if errorlevel 1 (echo [X] Couldn't write %OUT% - is the disk full? & exit /b 1)

> "dist\SoundBank\HOW TO INSTALL THE SOUND BANK.txt" (
  echo NexGen - installing the sound bank
  echo ==================================
  echo.
  echo The NexGen installer puts in the plugin only. The sounds come in this one file:
  echo     NexGen-SoundBank-%VER%.ngbank
  echo It is the same file for Mac and Windows.
  echo.
  echo 1. Install NexGen first - Mac: NexGen-...-macOS.pkg   Windows: NexGen-...-Setup.exe
  echo 2. Open NexGen - the standalone app or the plugin in your DAW.
  echo 3. Click BANK - top right of the page bar. With no bank yet, that panel opens by itself.
  echo 4. Click "Install bank file .ngbank..." and pick NexGen-SoundBank-%VER%.ngbank
  echo 5. Wait for the progress bar. The sounds load straight away - no restart needed.
  echo.
  echo Where it goes:
  echo     Mac:     ~/Library/Application Support/OCR Audio/NexGen/NexGen.ngbank
  echo     Windows: %%APPDATA%%\OCR Audio\NexGen\NexGen.ngbank
  echo Every NexGen format - VST3, AU, app - uses that one copy. You can delete the downloaded file afterwards.
  echo.
  echo Your own one-shots: BANK ^> "Add one-shots folder..." - or drag a folder onto NexGen.
  echo New bank version? Do the same steps - it replaces the old one.
  echo.
  echo "NO SOUND BANK" on screen? Do steps 2-5 again. Mac: if the file won't open, make sure it finished
  echo downloading - the size should match - and that the disk has room for it.
)

for %%F in ("%OUT%") do set /a "MB=%%~zF/1048576"
echo.
echo [OK] Sound bank ready: %OUT%  (%MB% MB)
echo      Ship it next to the installers, with "HOW TO INSTALL THE SOUND BANK.txt".
exit /b 0
