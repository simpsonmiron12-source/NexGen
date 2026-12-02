#!/bin/bash
# Builds NexGen-<version>-macOS.pkg from a folder containing NexGen.vst3, NexGen.component, NexGen.app,
# plus the sound bank (installed once, shared by all three).
# Usage: installer/mac/build-pkg.sh <folder-with-built-plugins> <output-dir> [<NexGen.ngbank>]
# Runs in the cloud build; also works on any Mac with Xcode command line tools.
set -euo pipefail
cd "$(dirname "$0")/../.."

SRC="${1:-dist/macOS}"
OUT="${2:-dist/Installers}"
BANK="${3:-}"    # optional: normally the sound bank ships separately and is installed from inside NexGen
VERSION=$(grep -m1 -oE 'project\(NexGen VERSION [0-9.]+' CMakeLists.txt | awk '{print $3}')
WORK=$(mktemp -d)
mkdir -p "$OUT"

make_component () {   # name  source-bundle  install-location  identifier  [scripts-dir]
    local name="$1" bundle="$2" location="$3" ident="$4" scripts="${5:-}"
    mkdir -p "$WORK/$name/root"
    cp -R "$bundle" "$WORK/$name/root/"
    # Stop macOS from "relocating" the install if a copy of the bundle exists elsewhere on disk
    pkgbuild --analyze --root "$WORK/$name/root" "$WORK/$name/component.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$name/component.plist"
    local extra=()
    if [ -n "$scripts" ]; then chmod +x "$scripts"/*; extra=(--scripts "$scripts"); fi
    pkgbuild --root "$WORK/$name/root" --component-plist "$WORK/$name/component.plist" \
             --identifier "$ident" --version "$VERSION" --install-location "$location" \
             ${extra[@]+"${extra[@]}"} "$WORK/NexGen-$name.pkg"
}

DIST=installer/mac/distribution.xml
if [ -n "$BANK" ] && [ -f "$BANK" ]; then
    # Optional: put the sound bank in the installer too (/Library/Application Support/OCR Audio/NexGen)
    mkdir -p "$WORK/Bank/root"
    cp "$BANK" "$WORK/Bank/root/NexGen.ngbank"
    pkgbuild --root "$WORK/Bank/root" --identifier com.ocraudio.nexgen.bank --version "$VERSION" \
             --install-location "/Library/Application Support/OCR Audio/NexGen" "$WORK/NexGen-Bank.pkg"
    DIST=installer/mac/distribution-with-bank.xml
fi

make_component VST3 "$SRC/NexGen.vst3"      "/Library/Audio/Plug-Ins/VST3"       com.ocraudio.nexgen.vst3
make_component AU   "$SRC/NexGen.component" "/Library/Audio/Plug-Ins/Components" com.ocraudio.nexgen.au installer/mac/scripts
make_component App  "$SRC/NexGen.app"       "/Applications"                      com.ocraudio.nexgen.app

productbuild --distribution "$DIST" \
             --resources installer/mac/resources \
             --package-path "$WORK" \
             --version "$VERSION" \
             "$OUT/NexGen-$VERSION-macOS.pkg"

# Optional: sign the installer if a Developer ID Installer identity is available
if [ -n "${MAC_INSTALLER_IDENTITY:-}" ]; then
    productsign --sign "$MAC_INSTALLER_IDENTITY" "$OUT/NexGen-$VERSION-macOS.pkg" "$OUT/NexGen-$VERSION-macOS-signed.pkg"
    mv "$OUT/NexGen-$VERSION-macOS-signed.pkg" "$OUT/NexGen-$VERSION-macOS.pkg"
fi

rm -rf "$WORK"
echo "Built $OUT/NexGen-$VERSION-macOS.pkg"
