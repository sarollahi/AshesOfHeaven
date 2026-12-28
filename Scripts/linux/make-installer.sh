#!/usr/bin/env bash
set -euo pipefail

# Puts a packaged Linux game into an installer for Ubuntu, Kubuntu, Debian and their relatives.
# Usage: make-installer.sh <package folder> <version> <output folder>
# Prints the path of the installer. Needs dpkg-deb.

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PACKAGE="$(cd "$1" && pwd)"
VERSION="$2"
mkdir -p "$3"
OUTPUT="$(cd "$3" && pwd)"
NAME=ashes-of-heaven
PAGE=https://github.com/sarollahi/AshesOfHeaven
[[ -x "$PACKAGE/AshesOfHeaven.sh" ]] || { echo "ERROR: no packaged game in $PACKAGE." >&2; exit 2; }
[[ "$VERSION" =~ ^[0-9]+(\.[0-9]+)+$ ]] || { echo "ERROR: '$VERSION' is not a version like 0.1.12." >&2; exit 2; }

ROOT="$(mktemp -d "$OUTPUT/.installer.XXXXXX")"
trap 'rm -rf "$ROOT"' EXIT
GAME="$ROOT/opt/$NAME"
mkdir -p "$GAME" "$ROOT/DEBIAN" "$ROOT/usr/bin" "$ROOT/usr/share/applications" "$ROOT/usr/share/doc/$NAME" "$ROOT/usr/share/icons/hicolor/512x512/apps"

# Not the pictures and saves of someone who has played from this folder, and not the tools for
# graphics programmers that a development package carries (a quarter of its size).
tar -C "$PACKAGE" --exclude=./AshesOfHeaven/Saved* --exclude='./Manifest_*.txt' --exclude='libVkLayer_*' --exclude='VkLayer_*.json' -cf - . | tar -C "$GAME" -xf -
# The start script would make the game executable, which only its owner may do and which it already is.
sed -i '/^chmod +x /d' "$GAME/AshesOfHeaven.sh"
# Tells the engine to keep saves and settings in ~/.config/Epic/AshesOfHeaven, not next to the game.
mkdir -p "$GAME/Engine/Build"
echo "Installed by the $NAME package." > "$GAME/Engine/Build/InstalledProjectBuild.txt"

install -m 755 "$HERE/$NAME" "$ROOT/usr/bin/$NAME"
install -m 644 "$HERE/$NAME.png" "$ROOT/usr/share/icons/hicolor/512x512/apps/$NAME.png"

# entry <file> <name> <comment> <command>
entry() {
  cat > "$ROOT/usr/share/applications/$1.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$2
Comment=$3
Exec=$4
Icon=$NAME
Terminal=false
Categories=Game;ActionGame;
EOF
}
entry "$NAME" "Ashes of Heaven" "Lead the survivors out of Erebus" "$NAME"
entry "$NAME-low" "Ashes of Heaven (low graphics)" "For older computers and built-in graphics" "$NAME --low"

cat > "$ROOT/usr/share/doc/$NAME/copyright" <<EOF
Ashes of Heaven
$PAGE

Ashes of Heaven uses Unreal(R) Engine. Unreal(R) is a trademark or registered trademark of
Epic Games, Inc. in the United States of America and elsewhere.
Unreal(R) Engine, Copyright 1998 - $(date +%Y), Epic Games, Inc. All rights reserved.

$(cat "$HERE/../../Build/NOTICE.txt")

$(cat "$PACKAGE/NOTICES.txt" 2>/dev/null || true)
EOF

cat > "$ROOT/DEBIAN/control" <<EOF
Package: $NAME
Version: $VERSION
Architecture: amd64
Section: games
Priority: optional
Maintainer: sarollahi <sarollahi@users.noreply.github.com>
Homepage: $PAGE
Installed-Size: $(du -sk --apparent-size "$ROOT/opt" "$ROOT/usr" | awk '{s += $1} END {print s}')
Depends: libc6 (>= 2.28), libgcc-s1, libvulkan1, libx11-6, libxcursor1, libxext6, libxfixes3, libxi6, libxkbcommon0, libxrandr2, libxss1, libasound2t64 | libasound2, libpulse0, libudev1
Recommends: mesa-vulkan-drivers | nvidia-driver
Description: Science fiction shooter set in the last hours of a colony
 Erebus was a human colony. Then came the Veil. Lead the survivors of
 District Nine through the collapse, in six levels.
 .
 Needs a graphics card with Vulkan.
EOF

# Everybody may read the game, and only root may change it.
chmod -R u=rwX,go=rX "$ROOT"
INSTALLER="$OUTPUT/${NAME}_${VERSION}_amd64.deb"
dpkg-deb --root-owner-group -Zzstd -z9 --build "$ROOT" "$INSTALLER" >&2
echo "$INSTALLER"
