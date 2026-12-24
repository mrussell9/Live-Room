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

# Checked before the running app is stopped, so a refusal leaves the band's app as it was.
# The app has no Frameworks folder any more (MLX went with song splitting, 2026-12-23): one left in the build would be installed with it
[[ ! -e "$BUILT/Contents/Frameworks" ]] || { echo "The build still holds $BUILT/Contents/Frameworks (MLX, from when songs were split). Delete that folder, build again, then deploy. Not installed."; exit 1; }
# the import helper is part of the app: without it Import audio would not work, so nothing is installed
"$BUILT/Contents/MacOS/liveroom-media" version >/dev/null || { echo "The import helper (liveroom-media) in the build is missing or does not start: Import audio would not work. Not installed."; exit 1; }

# stop only the installed copy, not a test copy
pkill -f "dist/Live Room.app/Contents/MacOS" 2>/dev/null || true
for i in {1..20}; do pgrep -f "dist/Live Room.app/Contents/MacOS" >/dev/null || break; sleep 0.5; done

rm -rf "$INSTALLED"
mkdir -p dist
cp -R "$BUILT" "$INSTALLED"

HELPER="$INSTALLED/Contents/MacOS/liveroom-media"
if [[ -f "$KEYCHAIN" ]]; then
    security unlock-keychain -p "$(cat "$SIGNING/keychain-password")" "$KEYCHAIN"
    # the import helper first (inside out), with the same identity, then the app
    codesign --force -s "$IDENTITY" --keychain "$KEYCHAIN" --identifier com.local.liveroom.media "$HELPER"
    codesign --force --deep -s "$IDENTITY" --keychain "$KEYCHAIN" --identifier com.local.liveroom "$INSTALLED"
    codesign --verify --deep --strict "$INSTALLED" || { echo "The installed app's signature does not check out."; exit 1; }
else
    echo "No signing keychain found: installing unsigned (macOS may ask for the microphone again)."
fi

# the import helper must start from inside the installed app; if it does not, the app is still started (the band is
# never left without it) and the deploy ends as failed
HELPER_FAILED=0
"$HELPER" version >/dev/null || { echo "The import helper in the installed app does not start: Import audio would not work."; HELPER_FAILED=1; }

# macOS sometimes refuses to open an app in the moment after it was closed; wait and try again
open "$INSTALLED" || { sleep 3; open "$INSTALLED"; }

for i in {1..40}; do
    if curl -s -m 1 localhost:8750/state >/dev/null; then echo "Live Room is up (after ${i}s)."; exit $HELPER_FAILED; fi
    sleep 1
done

echo "Live Room started but is not answering yet. If a microphone prompt is showing on the Mac, allow it."
exit 1
