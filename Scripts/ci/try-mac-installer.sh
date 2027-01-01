#!/usr/bin/env bash
set -euo pipefail

# Copies the game from its disk image into Applications as a player does, starts it, photographs the
# screen and removes it. Meant for a clean GitHub runner with one of Apple's processors.
#
# The runner is a virtual Mac. Unreal does not accept its graphics ("Rendering support for Intel based
# Mac has been removed"), so the game starts without any. This shows that the signed game starts, finds
# its content and goes on running. How it looks, and whether a Mac has the right graphics for it, only a
# real Mac can show.
# Usage: try-mac-installer.sh <image> <output folder> [--stand-in]
# --stand-in: the image holds a small program instead of the game, so only the installing is tried.

IMAGE="$1"
mkdir -p "$2"
OUTPUT="$(cd "$2" && pwd)"
STAND_IN="${3:-}"
APP="/Applications/Ashes of Heaven.app"
MOUNT="$(mktemp -d)"

fail() { echo "::error::$*"; exit 1; }
GAME=""
trap '[[ -z "$GAME" ]] || kill -9 "$GAME" 2>/dev/null || true; hdiutil detach -quiet "$MOUNT" 2>/dev/null || true' EXIT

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
  running() { kill -0 "$GAME" 2>/dev/null; }
  stopped() { tail -40 "$OUTPUT/game.log"; fail "$1"; }
  # Unreal writes this file once it is past the start of its graphics.
  settings() { find "$HOME/Library/Application Support/Epic" "$HOME/Library/Containers" -path '*AshesOfHeaven*' -name GameUserSettings.ini 2>/dev/null | head -1 || true; }
  [[ -z "$(settings)" ]] || fail "This Mac is not clean, the game was started here before."

  # -unattended: a message ends the game. Without it, it would wait for a click that never comes.
  "$program" -nullrhi -unattended -nosound >"$OUTPUT/game.log" 2>&1 &
  GAME=$!
  end=$((SECONDS + 300))
  while [[ -z "$(settings)" ]]; do
    running || stopped "The installed game stopped by itself."
    (( SECONDS < end )) || stopped "The installed game did not get past its start within five minutes."
    sleep 5
  done
  # It has to go on running, too.
  sleep 60
  screencapture -x "$OUTPUT/installed-game.png" || true
  running || stopped "The installed game stopped after its start."

  # A game that waits behind a message, or hangs, does not end when it is asked to.
  kill "$GAME"
  for _ in $(seq 60); do running || break; sleep 1; done
  running && stopped "The installed game does not end when it is asked to."
  wait "$GAME" 2>/dev/null || true
  GAME=""
fi
rm -rf "$APP"
echo "Copied into Applications, started and removed."
