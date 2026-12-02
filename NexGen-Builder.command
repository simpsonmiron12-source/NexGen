#!/bin/bash
# NexGen Builder for macOS - double-click (first time: right-click > Open).
# Same steps as the Windows builder: DEV / RELEASE builds, sound bank, install, installer (.pkg).
cd "$(dirname "$0")" || exit 1

VERSION=$(grep -m1 -oE 'project\(NexGen VERSION [0-9.]+' CMakeLists.txt | awk '{print $3}')
PLUG="$HOME/Library/Audio/Plug-Ins"
[ -x /Applications/CMake.app/Contents/bin/cmake ] && export PATH="/Applications/CMake.app/Contents/bin:$PATH"
[ -x /opt/homebrew/bin/brew ] && export PATH="/opt/homebrew/bin:$PATH"
[ -x /usr/local/bin/brew ] && export PATH="/usr/local/bin:$PATH"

AMBER=$'\033[38;5;214m'; DIM=$'\033[2m'; GREEN=$'\033[32m'; RED=$'\033[31m'; OFF=$'\033[0m'
ok()   { echo "  ${GREEN}[OK]${OFF} $*"; }
fail() { echo "  ${RED}[X]${OFF} $*"; return 1; }
pause_menu() { echo; read -n1 -r -s -p "  Press any key to return to the menu..."; echo; }

is_audio_find() { find -L "$1" ${2:+-maxdepth $2} -type f \( -iname '*.wav' -o -iname '*.wave' -o -iname '*.aif' -o -iname '*.aiff' -o -iname '*.flac' \) 2>/dev/null; }
has_audio()     { [ -n "$(is_audio_find "$1" "$2" | head -1)" ]; }

bank_status() {
    local out="" total=0 d n name
    for d in BankSource/[A-Z]; do
        [ -d "$d" ] || continue
        n=$(is_audio_find "$d" | wc -l | tr -d ' ')
        name=$(basename "$(head -1 "$d/.source.txt" 2>/dev/null || echo "$d")")
        out="$out  $(basename "$d") $name ($n)"
        total=$((total + n))
    done
    if [ "$total" -gt 0 ]; then echo "${GREEN}${total} sounds${OFF} -${out}"
    elif has_audio BankSource; then echo "${AMBER}old single-folder bank (bank A) - add your folders again for A, B, C${OFF}"
    else echo "${RED}no banks - add your folders (option 2)${OFF}"; fi
}

license_status() {
    if grep -qE 'publicKeyModulusHex *= *"[0-9a-fA-F]+"' Source/ocr_licensing/LicenseServerConfig.h 2>/dev/null; then
        echo "${GREEN}ON${OFF} (release builds: trial + OCRA keys)"
    else
        echo "${RED}OFF${OFF} (every build unlocked - set it up in the Windows builder or copy LicenseServerConfig.h from CompMan)"
    fi
}

check_tools() {
    echo; echo " [ CHECK TOOLS ]"
    if ! xcode-select -p >/dev/null 2>&1; then
        echo "  Installing Xcode Command Line Tools (a window pops up)..."
        xcode-select --install
        fail "Finish that installer, then run Check tools again."; return 1
    fi
    ok "Xcode Command Line Tools"
    if ! command -v cmake >/dev/null 2>&1; then
        if command -v brew >/dev/null 2>&1; then
            echo "  Installing CMake with Homebrew..."; brew install cmake || return 1
        else
            echo "  CMake not found. Get the macOS .dmg from https://cmake.org/download/, drag it to Applications, then run this again."
            open "https://cmake.org/download/"; return 1
        fi
    fi
    ok "CMake $(cmake --version | head -1 | awk '{print $3}')"
    command -v git >/dev/null 2>&1 && ok "Git" || fail "Git missing (comes with the Command Line Tools)"
}

# A picked folder is ONE bank (its subfolders = categories) or a folder of BANKS (each subfolder has categories)
bank_folders() {
    local p="$1" subs=() banklike=0 d s
    if has_audio "$p" 1; then echo "$p"; return; fi
    while IFS= read -r d; do has_audio "$d" && subs+=("$d"); done < <(find -L "$p" -mindepth 1 -maxdepth 1 -type d ! -name '__MACOSX' | sort)
    if [ "${#subs[@]}" -le 1 ]; then echo "$p"; return; fi
    for d in "${subs[@]}"; do
        while IFS= read -r s; do if has_audio "$s"; then banklike=$((banklike + 1)); break; fi; done < <(find -L "$d" -mindepth 1 -maxdepth 1 -type d)
    done
    if [ $((banklike * 2)) -gt "${#subs[@]}" ]; then printf '%s\n' "${subs[@]}"; else echo "$p"; fi
}

select_bank() {
    echo; echo " [ ADD SOUND BANK FOLDER(S) ]"
    echo "  Each bank folder becomes the next letter (A, B, C ...). Its subfolders (Bells, Keys, Bass ...) are the categories."
    local src
    src=$(osascript -e 'try' -e 'POSIX path of (choose folder with prompt "Pick a bank folder (subfolders = categories) - or a folder holding several banks")' -e 'end try' 2>/dev/null)
    [ -n "$src" ] || { echo "  Cancelled."; return 0; }
    src="${src%/}"
    mkdir -p BankSource
    # an old single-folder bank is replaced
    if ! ls -d BankSource/[A-Z] >/dev/null 2>&1 && has_audio BankSource; then
        find BankSource -mindepth 1 -maxdepth 1 ! -name banks.json -exec rm -rf {} +
        echo "  Removed the old single-folder bank."
    fi
    local f letter L
    while IFS= read -r f; do
        letter=""
        for L in BankSource/[A-Z]; do   # re-adding the same folder updates its letter
            [ -f "$L/.source.txt" ] && [ "$(basename "$(head -1 "$L/.source.txt")")" = "$(basename "$f")" ] && letter=$(basename "$L")
        done
        if [ -z "$letter" ]; then
            for L in A B C D E F G H I J K L M N O P Q R S T U V W X Y Z; do [ -d "BankSource/$L" ] || { letter=$L; break; }; done
        fi
        [ -n "$letter" ] || { fail "All 26 bank letters are used"; return 1; }
        echo "  Bank $letter  <-  $f"
        rsync -a --delete --prune-empty-dirs --exclude='__MACOSX' --exclude='.*' --include='*/' \
              --include='*.wav' --include='*.WAV' --include='*.wave' --include='*.aif' --include='*.aiff' \
              --include='*.flac' --exclude='*' "$f/" "BankSource/$letter/" || { fail "Copy failed"; return 1; }
        echo "$f" > "BankSource/$letter/.source.txt"
    done < <(bank_folders "$src")
    rm -f BankSource/banks.json   # names now come from each bank's .source.txt
    ok "Banks: $(bank_status)"
    echo "  They're compiled into the plugin on the next build."
}

remove_banks() {
    read -r -p "  Remove every bank from BankSource? (your original folders are not touched) [y/N]: " yn
    [[ "$yn" =~ ^[Yy]$ ]] && rm -rf BankSource && mkdir -p BankSource && ok "All banks removed"
}

configure() {   # $1 = dev|release
    local dir="build-mac-$1" flag="ON"
    [ "$1" = "release" ] && flag="OFF"
    cmake -S . -B "$dir" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DNEXGEN_DEVELOPER_BUILD=$flag -Wno-dev
}

compile_bank() {
    echo; echo " [ COMPILE BANK ]"
    has_audio BankSource || { fail "No banks yet - add your folders (option 2)"; return 1; }
    configure dev >/dev/null || { fail "Configure failed"; return 1; }
    cmake --build build-mac-dev --target NexGenBankCompiler -j "$(sysctl -n hw.ncpu)" >/dev/null || { fail "Couldn't build the bank compiler"; return 1; }
    "build-mac-dev/NexGenBankCompiler_artefacts/Release/NexGenBankCompiler" --in BankSource --meta Bank/bank.json --presets Bank/Presets/Factory --out build-mac-dev/NexGen.ngbank --force
}

build() {      # $1 = dev|release
    echo; echo " [ BUILD $(echo "$1" | tr a-z A-Z) ]"
    [ "$1" = "dev" ] && echo "  DEVELOPER build - unlocked forever, no licensing" || echo "  RELEASE build - 30-day trial + OCR Audio license"
    ls BankSource/* >/dev/null 2>&1 || echo "  ${AMBER}[!]${OFF} No sound bank selected - the plugin will have no sounds."
    configure "$1" || { fail "Configure failed"; return 1; }
    cmake --build "build-mac-$1" --config Release -j "$(sysctl -n hw.ncpu)" || { fail "Build failed - scroll up for the first error"; return 1; }
    local art="build-mac-$1/NexGen_artefacts/Release" out="dist/macOS-$1"
    rm -rf "$out"; mkdir -p "$out"
    cp -R "$art/VST3/NexGen.vst3" "$art/AU/NexGen.component" "$art/Standalone/NexGen.app" "$out/"
    for b in "$out"/NexGen.*; do codesign --force --deep -s - "$b" >/dev/null 2>&1; done
    echo "$out" > dist/last-mac-build.txt
    echo; ok "Built (Apple Silicon + Intel, sound bank inside): $out"
}

install_last() {
    echo; echo " [ INSTALL ]"
    local src; src=$(cat dist/last-mac-build.txt 2>/dev/null)
    [ -d "$src/NexGen.vst3" ] || { fail "Nothing built yet"; return 1; }
    mkdir -p "$PLUG/Components" "$PLUG/VST3" "$HOME/Applications"
    for pair in "NexGen.component:$PLUG/Components" "NexGen.vst3:$PLUG/VST3" "NexGen.app:$HOME/Applications"; do
        local b="${pair%%:*}" dst="${pair#*:}"
        rm -rf "${dst:?}/$b"; cp -R "$src/$b" "$dst/" && xattr -dr com.apple.quarantine "$dst/$b" 2>/dev/null
        ok "$b -> $dst"
    done
    killall -9 AudioComponentRegistrar >/dev/null 2>&1
    read -r -p "  Run Apple's AU validation (auval) now? [y/N]: " yn
    [[ "$yn" =~ ^[Yy]$ ]] && auval -v aumu Nxg1 Ocra | tail -n 5
    echo "  Rescan plugins in your DAW. Logic: AU Instruments > OCR Audio > NexGen."
}

make_pkg() {
    echo; echo " [ MAC INSTALLER (.pkg) ]"
    [ -d dist/macOS-release/NexGen.vst3 ] || { fail "Build RELEASE first - installers are made from the release build"; return 1; }
    chmod +x installer/mac/build-pkg.sh installer/mac/scripts/postinstall
    installer/mac/build-pkg.sh dist/macOS-release dist/Installers && ok "dist/Installers/NexGen-$VERSION-macOS.pkg"
    echo "  For public release: sign + notarize with an Apple Developer ID (the cloud build does this when the secrets are set)."
}

while true; do
    clear
    echo
    echo "  ${AMBER}==================================================${OFF}"
    echo "     ${AMBER}N E X G E N${OFF}   //   B U I L D E R   (macOS)   v$VERSION"
    echo "  ${AMBER}==================================================${OFF}"
    echo "  Banks:      $(bank_status)"
    echo "  Licensing:  $(license_status)"
    echo
    echo "    1  Check tools"
    echo "    2  Add bank folder(s)  ${DIM}each one becomes A, B, C ...${OFF}"
    echo "    3  Compile banks now (check them)"
    echo "    4  Build DEV        ${DIM}unlocked, free forever${OFF}"
    echo "    5  Build RELEASE    ${DIM}30-day trial + OCR Audio license${OFF}"
    echo "    6  Install last build on this Mac"
    echo "    7  Make Mac installer (.pkg) from the release build"
    echo "    8  Open output folder"
    echo "    9  Clean"
    echo "    r  Remove all banks"
    echo "    0  Exit"
    echo
    read -r -p "  Pick a number: " choice
    case "$choice" in
        1) check_tools;          pause_menu ;;
        2) select_bank;          pause_menu ;;
        3) compile_bank;         pause_menu ;;
        4) build dev;            pause_menu ;;
        5) build release;        pause_menu ;;
        6) install_last;         pause_menu ;;
        7) make_pkg;             pause_menu ;;
        8) mkdir -p dist; open dist ;;
        r|R) remove_banks;       pause_menu ;;
        9) read -r -p "  Delete build-mac-* and dist? [y/N]: " yn; [[ "$yn" =~ ^[Yy]$ ]] && rm -rf build-mac-* dist && ok "Cleaned"; pause_menu ;;
        0) exit 0 ;;
    esac
done
