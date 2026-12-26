#!/usr/bin/env bash
set -euo pipefail

# Installs the game on this computer, starts it from its menu entry's command, photographs it and
# removes it again. Meant for a clean GitHub runner, which shows whether the installer names every
# library the game needs. Without a graphics card the game draws on the processor.
# Usage: try-installer.sh <installer> <output folder>

INSTALLER="$(readlink -f "$1")"
mkdir -p "$2"
OUTPUT="$(cd "$2" && pwd)"
SAVED="$HOME/.config/Epic/AshesOfHeaven/Saved"

fail() { echo "::error::$*"; exit 1; }

export DEBIAN_FRONTEND=noninteractive
sudo apt-get update -qq
sudo apt-get install -y "$INSTALLER" | tail -3
for file in /usr/share/applications/ashes-of-heaven.desktop /usr/share/applications/ashes-of-heaven-low.desktop; do
  [[ -s "$file" ]] || fail "$file is not installed."
  program="$(sed -n 's/^Exec=\([^ ]*\).*/\1/p' "$file")"
  command -v "$program" >/dev/null || fail "$file starts $program, which does not exist."
done
missing="$(find /opt/ashes-of-heaven -path '*Binaries/Linux/AshesOfHeaven*' -type f -perm -u+x -exec ldd {} + | grep "not found" || true)"
[[ -z "$missing" ]] || fail "The installer does not ask for a library the game needs: $missing"

# For the picture only, so they are installed after the game has shown what it brings itself.
sudo apt-get install -y -qq xvfb imagemagick mesa-vulkan-drivers >/dev/null
Xvfb :99 -screen 0 960x540x24 >/dev/null 2>&1 &
SCREEN=$!
GAME=""
stop() { [[ -z "$GAME" ]] || kill -- "-$GAME" 2>/dev/null || true; }
trap 'stop; kill "$SCREEN" 2>/dev/null || true' EXIT
export DISPLAY=:99
sleep 2

touch "$OUTPUT/started"
AH_SOFTWARE_VULKAN=1 setsid ashes-of-heaven --low -nosound >"$OUTPUT/game.log" 2>&1 &
GAME=$!
# The main menu has many colours; a black screen or an error message has not.
seen=0
end=$((SECONDS + 420))
while (( SECONDS < end )); do
  sleep 10
  kill -0 "$GAME" 2>/dev/null || { tail -40 "$OUTPUT/game.log"; fail "The installed game stopped by itself."; }
  import -window root "$OUTPUT/installed-game.png"
  seen="$(identify -format '%k' "$OUTPUT/installed-game.png")"
  (( seen > 2000 )) && break
done
(( seen > 2000 )) || fail "The installed game showed no picture within seven minutes ($seen colours)."
# It has to go on running, too.
sleep 30
kill -0 "$GAME" 2>/dev/null || { tail -40 "$OUTPUT/game.log"; fail "The installed game stopped after its first picture."; }
import -window root "$OUTPUT/installed-game.png"
stop
wait "$GAME" 2>/dev/null || true
GAME=""

[[ -d "$SAVED" ]] || fail "The game keeps no settings in $SAVED."
written="$(find /opt/ashes-of-heaven -newer "$OUTPUT/started" | head -3)"
[[ -z "$written" ]] || fail "The game writes into its own folder: $written"
rm "$OUTPUT/started"

sudo apt-get remove -y ashes-of-heaven >/dev/null
[[ ! -e /opt/ashes-of-heaven && ! -e /usr/bin/ashes-of-heaven ]] || fail "Removing the game leaves files behind."
echo "Installed, started, photographed ($seen colours) and removed."
