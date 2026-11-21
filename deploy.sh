#!/bin/zsh
# Builds Live Room, installs it as dist/Live Room.app and starts it.
#
# The installed copy is signed with a certificate kept just for this (in its own keychain, under
# ~/Library/Application Support/LiveRoom/signing). Because the signature stays the same from one
# build to the next, macOS keeps the microphone permission it was given instead of asking again
# each time, which used to leave the app frozen at start-up until someone answered.
#
# The build folder's copy is left alone, so a test copy can run from there beside the real one:
#   LIVEROOM_DATA_DIR=<folder> "build/LiveRoom_artefacts/Release/Live Room.app/Contents/MacOS/Live Room"

set -e
cd "${0:A:h}"

BUILT="build/LiveRoom_artefacts/Release/Live Room.app"
INSTALLED="dist/Live Room.app"
SIGNING="$HOME/Library/Application Support/LiveRoom/signing"
KEYCHAIN="$SIGNING/liveroom-signing.keychain-db"
IDENTITY="Live Room Local Signing"

cmake --build build

# stop only the installed copy, not a test copy
pkill -f "dist/Live Room.app/Contents/MacOS" 2>/dev/null || true
for i in {1..20}; do pgrep -f "dist/Live Room.app/Contents/MacOS" >/dev/null || break; sleep 0.5; done

rm -rf "$INSTALLED"
mkdir -p dist
cp -R "$BUILT" "$INSTALLED"

if [[ -f "$KEYCHAIN" ]]; then
    security unlock-keychain -p "$(cat "$SIGNING/keychain-password")" "$KEYCHAIN"
    codesign --force --deep -s "$IDENTITY" --keychain "$KEYCHAIN" --identifier com.local.liveroom "$INSTALLED"
else
    echo "No signing keychain found: installing unsigned (macOS may ask for the microphone again)."
fi

# macOS sometimes refuses to open an app in the moment after it was closed; wait and try again
open "$INSTALLED" || { sleep 3; open "$INSTALLED"; }

for i in {1..40}; do
    if curl -s -m 1 localhost:8750/state >/dev/null; then echo "Live Room is up (after ${i}s)."; exit 0; fi
    sleep 1
done

echo "Live Room started but is not answering yet. If a microphone prompt is showing on the Mac, allow it."
exit 1
