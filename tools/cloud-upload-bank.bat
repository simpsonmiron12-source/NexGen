@echo off
REM Compiles BankSource into NexGen.ngbank and uploads it to the repo's "bank" release, where the cloud build
REM picks it up. Skipped when the bank hasn't changed since the last upload to this repo.
setlocal EnableExtensions
cd /d "%~dp0.."
if not defined REPO call "%~dp0cloud-env.bat" || exit /b 1

call "%~dp0compile-bank.bat" >"%TEMP%\nexgen-bank.log" 2>&1
if errorlevel 1 (type "%TEMP%\nexgen-bank.log" & echo [X] The sound bank didn't compile. & exit /b 1)
findstr /c:"Bank " /c:"Presets:" /c:"[OK]" "%TEMP%\nexgen-bank.log"

set "HASH="
for /f "delims=" %%h in ('certutil -hashfile "build-dev\NexGen.ngbank" SHA256 ^| findstr /v ":"') do if not defined HASH set "HASH=%%h"
set "HASH=%HASH: =%"
if not exist dist mkdir dist
set "MARK=dist\.bank-uploaded-%LOGIN%-%NEXGEN_REPO_NAME%.txt"
set "LAST="
if exist "%MARK%" set /p LAST=<"%MARK%"

gh release view bank --repo %REPO% --json tagName >nul 2>nul
if errorlevel 1 (
    gh release create bank --repo %REPO% --title "NexGen sound bank" --notes "Compiled sound bank (NexGen.ngbank) used by the cloud build. Uploaded by the NexGen Builder - don't delete it." >nul
    if errorlevel 1 (echo [X] Couldn't create the "bank" release on %REPO%. & exit /b 1)
    set "LAST="
)

if /I "%LAST%"=="%HASH%" (
    echo [OK] Sound bank unchanged since the last upload - skipped
    exit /b 0
)
for %%F in ("build-dev\NexGen.ngbank") do set /a MB=%%~zF / 1048576
echo Uploading the sound bank ^(%MB% MB^) - this takes a few minutes the first time...
gh release upload bank "build-dev\NexGen.ngbank" --repo %REPO% --clobber
if errorlevel 1 (echo [X] Sound bank upload failed. & exit /b 1)
>"%MARK%" echo %HASH%
echo [OK] Sound bank uploaded
exit /b 0
