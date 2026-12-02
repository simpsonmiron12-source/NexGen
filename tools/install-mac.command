#!/bin/bash
# Double-click on a Mac to install NexGen (VST3 + Audio Unit + app) for your user.
cd "$(dirname "$0")"
set -e

VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3_DIR" "$AU_DIR"

echo "Installing NexGen..."
rm -rf "$VST3_DIR/NexGen.vst3" "$AU_DIR/NexGen.component"
cp -R NexGen.vst3 "$VST3_DIR/"
cp -R NexGen.component "$AU_DIR/"
[ -d NexGen.app ] && rm -rf "/Applications/NexGen.app" && cp -R NexGen.app /Applications/ || true

# The cloud build is not notarized yet, so remove the "downloaded from the internet" flag.
xattr -dr com.apple.quarantine "$VST3_DIR/NexGen.vst3" "$AU_DIR/NexGen.component" 2>/dev/null || true
xattr -dr com.apple.quarantine /Applications/NexGen.app 2>/dev/null || true

# Make Logic / GarageBand notice the new Audio Unit
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "Done!"
echo "  VST3: $VST3_DIR/NexGen.vst3"
echo "  AU:   $AU_DIR/NexGen.component"
echo "  App:  /Applications/NexGen.app"
echo "Restart your DAW and rescan plugins."
read -n 1 -s -r -p "Press any key to close..."
