#!/usr/bin/env bash
set -euo pipefail

# Starts a packaged Linux build on a virtual screen with software Vulkan and photographs it.
# Usage: capture-linux-build.sh <package folder> <output folder>

PACKAGE="$(cd "$1" && pwd)"
mkdir -p "$2"
OUTPUT="$(cd "$2" && pwd)"

sudo apt-get update -qq
sudo apt-get install -y -qq xvfb xdotool imagemagick mesa-vulkan-drivers >/dev/null

Xvfb :99 -screen 0 960x540x24 >/dev/null 2>&1 &
XVFB=$!
GAME=""
stop() {
  [[ -z "$GAME" ]] || kill -- "-$GAME" 2>/dev/null || true
}
trap 'stop; kill "$XVFB" 2>/dev/null || true' EXIT
export DISPLAY=:99
sleep 2

status=0
for scene in menu field; do
  arguments=()
  [[ "$scene" == "menu" ]] || arguments+=(-NoFrontEnd)
  # Its own process group, so the game goes down with the script that started it.
  AH_SOFTWARE_VULKAN=1 setsid "$PACKAGE/play-low-spec.sh" -nosound "${arguments[@]}" >"$OUTPUT/$scene.log" 2>&1 &
  GAME=$!
  for shot in 1 2 3 4; do
    sleep 90
    if ! kill -0 "$GAME" 2>/dev/null; then
      echo "::warning::The game stopped by itself during the $scene run. See $scene.log."
      status=1
      break
    fi
    import -window root "$OUTPUT/$scene-$shot.png"
    if [[ "$scene" == "field" && "$shot" == 3 ]]; then
      # Without a window manager nothing has the keyboard until it is told to.
      xdotool search --onlyvisible --name Ashes windowfocus --sync 2>/dev/null || true
      xdotool keydown m sleep 2 keyup m
    fi
  done
  stop
  wait "$GAME" 2>/dev/null || true
  GAME=""
done
exit "$status"
