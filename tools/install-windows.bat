@echo off
REM Installs the most recent NexGen build (DEV or RELEASE) into Windows (needs admin):
REM   VST3 -> C:\Program Files\Common Files\VST3   (the sound bank is inside the plugin)
REM   App  -> C:\Program Files\OCR Audio\NexGen     + Start menu shortcut
setlocal EnableExtensions
cd /d "%~dp0.."

net session >nul 2>&1
if errorlevel 1 (
    echo Asking Windows for administrator permission...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs -Wait"
    exit /b %errorlevel%
)

set "SRC="
if exist "dist\last-windows-build.txt" set /p SRC=<"dist\last-windows-build.txt"
if defined SRC if not exist "%SRC%\NexGen.vst3" set "SRC="
if not defined SRC if exist "dist\Windows-DEV\NexGen.vst3" set "SRC=dist\Windows-DEV"
if not defined SRC if exist "dist\Windows\NexGen.vst3" set "SRC=dist\Windows"
if not defined SRC if exist "dist\Cloud\NexGen-Windows\NexGen.vst3" set "SRC=dist\Cloud\NexGen-Windows"
if not defined SRC (
    echo [X] No NexGen build found. Build first.
    exit /b 1
)
echo Installing from %SRC% ...

set "DEST=%CommonProgramFiles%\VST3\NexGen.vst3"
if exist "%DEST%" rmdir /s /q "%DEST%"
robocopy "%SRC%\NexGen.vst3" "%DEST%" /E /NFL /NDL /NJH /NJS >nul
if errorlevel 8 (
    echo [X] Copy failed. Close your DAW and try again.
    exit /b 1
)
echo [OK] VST3  -> %DEST%

set "APPDIR=%ProgramFiles%\OCR Audio\NexGen"
if not exist "%APPDIR%" mkdir "%APPDIR%"
copy /y "%SRC%\NexGen.exe" "%APPDIR%\NexGen.exe" >nul
if exist "%SRC%\NexGen.ngbank" copy /y "%SRC%\NexGen.ngbank" "%APPDIR%\NexGen.ngbank" >nul
powershell -NoProfile -Command "$s=(New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('CommonPrograms')+'\NexGen.lnk');$s.TargetPath='%APPDIR%\NexGen.exe';$s.Save()" >nul 2>&1
echo [OK] App   -> %APPDIR%\NexGen.exe  (Start menu: NexGen)
echo.
echo Rescan plugins in your DAW (FL Studio: Options ^> Manage plugins ^> Find plugins).
exit /b 0
