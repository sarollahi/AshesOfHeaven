#!/usr/bin/env bash
set -euo pipefail

# Copies the game from its disk image into Applications as a player does, starts it, photographs it
# and removes it. Meant for a clean GitHub runner with one of Apple's processors.
# Usage: try-mac-installer.sh <image> <output folder> [--stand-in]
# --stand-in: the image holds a small program instead of the game, so only the installing is tried.

IMAGE="$1"
mkdir -p "$2"
OUTPUT="$(cd "$2" && pwd)"
STAND_IN="${3:-}"
APP="/Applications/Ashes of Heaven.app"
MOUNT="$(mktemp -d)"

fail() { echo "::error::$*"; exit 1; }
trap 'hdiutil detach -quiet "$MOUNT" 2>/dev/null || true' EXIT

hdiutil attach -quiet -nobrowse -readonly -mountpoint "$MOUNT" "$IMAGE"
[[ "$(readlink "$MOUNT/Applications")" == /Applications && -s "$MOUNT/Read me first.txt" ]] || fail "The image is not complete."
ditto "$MOUNT/Ashes of Heaven.app" "$APP"
hdiutil detach -quiet "$MOUNT"

codesign --verify --deep --strict "$APP" || fail "The signature is broken."
if codesign -dvv "$APP" 2>&1 | grep -q "^Authority=Developer ID Application"; then
  # What macOS asks itself before the first start of a downloaded game.
  spctl --assess --type execute -vv "$APP" 2>&1 | tee /dev/stderr | grep -q "source=Notarized Developer ID" || fail "macOS would not open the game."
  xcrun stapler validate -q "$APP" || fail "The game does not carry Apple's proof with it."
fi
program="$APP/Contents/MacOS/$(plutil -extract CFBundleExecutable raw "$APP/Contents/Info.plist")"
[[ -x "$program" ]] || fail "$program cannot be started."
[[ -s "$APP/Contents/Resources/$(plutil -extract CFBundleIconFile raw "$APP/Contents/Info.plist")" ]] || fail "The icon is missing."
[[ -z "$(find "$APP" -name 'Manifest_*.txt' -o -name '*.dSYM')" ]] || fail "Files for programmers are in the image."

if [[ "$STAND_IN" == --stand-in ]]; then
  [[ "$("$program")" == *"stand-in"* ]] || fail "The program does not run."
else
  "$program" -windowed -ResX=960 -ResY=540 -nosound >"$OUTPUT/game.log" 2>&1 &
  GAME=$!
  for _ in $(seq 48); do
    sleep 10
    kill -0 "$GAME" 2>/dev/null || { tail -40 "$OUTPUT/game.log"; fail "The installed game stopped by itself."; }
    screencapture -x "$OUTPUT/installed-game.png" || true
  done
  kill "$GAME"
  wait "$GAME" 2>/dev/null || true
fi
rm -rf "$APP"
echo "Copied into Applications, started and removed."
