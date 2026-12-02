@echo off
REM Compiles BankSource\ into NexGen.ngbank right now and shows what's in it (category, root note per sound).
REM Builds don't need this - they do it automatically - but it's a quick way to check a new bank.
setlocal EnableExtensions
cd /d "%~dp0.."

dir /b /s BankSource\*.wav BankSource\*.aif BankSource\*.aiff BankSource\*.flac >nul 2>&1
if errorlevel 1 (echo [X] No banks yet - use "Add bank folder(s)" first. & exit /b 1)

call "%~dp0check-tools.bat" quiet
if errorlevel 1 exit /b 1

echo [1/2] Preparing the bank compiler...
cmake -S . -B build-dev -A x64 -Wno-dev -DNEXGEN_DEVELOPER_BUILD=ON >nul
if errorlevel 1 (echo [X] Configure failed - run it again to see why. & exit /b 1)
cmake --build build-dev --config Release --target NexGenBankCompiler --parallel >nul
if errorlevel 1 (echo [X] Couldn't build the bank compiler. & exit /b 1)

echo [2/2] Compiling the bank...
"build-dev\NexGenBankCompiler_artefacts\Release\NexGenBankCompiler.exe" --in BankSource --meta Bank\bank.json --presets Bank\Presets\Factory --out build-dev\NexGen.ngbank --force
if errorlevel 1 exit /b 1
exit /b 0
