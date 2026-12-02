@echo off
REM Copies sound bank folders into BankSource\<letter> - each one becomes bank A, B, C ... in NexGen.
REM Usage: tools\add-banks.bat "<list file>"   (one line per bank:  LETTER|C:\path\to\folder)
REM The builder's "Add bank folder(s)" button writes the list and the bank names (BankSource\banks.json).
setlocal EnableExtensions
cd /d "%~dp0.."

set "LIST=%~1"
if not exist "%LIST%" (echo [X] No bank list given. & exit /b 1)
if not exist "BankSource\" mkdir "BankSource"

set "FAILED=0"
for /f "usebackq tokens=1,* delims=|" %%a in ("%LIST%") do (
    echo.
    echo Bank %%a  ^<-  %%b
    if not exist "%%b\" (
        echo   [X] Folder not found: %%b
        set "FAILED=1"
    ) else (
        robocopy "%%b" "BankSource\%%a" *.wav *.wave *.aif *.aiff *.flac /MIR /XD __MACOSX .git /NFL /NDL /NJH /NJS /NP
        if errorlevel 8 (echo   [X] Copy failed & set "FAILED=1")
        set "COUNT=0"
        for /f %%c in ('dir /b /s "BankSource\%%a\*.wav" "BankSource\%%a\*.aif" "BankSource\%%a\*.aiff" "BankSource\%%a\*.flac" 2^>nul ^| find /c /v ""') do echo   [OK] %%c sounds
        echo %%b> "BankSource\%%a\.source.txt"
    )
)
echo.
if "%FAILED%"=="1" (echo [X] Some banks could not be added. & exit /b 1)
echo [OK] Banks ready. They're compiled into the plugin on the next build - "Compile banks now" checks them right away.
exit /b 0
