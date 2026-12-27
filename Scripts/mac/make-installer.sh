#!/usr/bin/env bash
set -euo pipefail

# Puts a packaged Mac game into a disk image, from which it is dragged into Applications.
# Usage: make-installer.sh <AshesOfHeaven.app> <version> <output folder>
# Prints the path of the image. Needs a Mac.

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP="$(cd "$1" && pwd)"
VERSION="$2"
mkdir -p "$3"
OUTPUT="$(cd "$3" && pwd)"
[[ -f "$APP/Contents/Info.plist" ]] || { echo "ERROR: no packaged game in $APP." >&2; exit 2; }
[[ "$VERSION" =~ ^[0-9]+(\.[0-9]+)+$ ]] || { echo "ERROR: '$VERSION' is not a version like 0.1.12." >&2; exit 2; }

ROOT="$(mktemp -d "$OUTPUT/.installer.XXXXXX")"
trap 'rm -rf "$ROOT"' EXIT
GAME="$ROOT/Ashes of Heaven.app"
ditto "$APP" "$GAME"
rm -rf "$GAME"/Contents/UE/Manifest_*.txt "$GAME"/Contents/UE/AshesOfHeaven/Saved
plist="$GAME/Contents/Info.plist"
set_key() { plutil -replace "$1" -string "$2" "$plist"; }
set_key CFBundleShortVersionString "$VERSION"
set_key CFBundleVersion "$VERSION"
set_key CFBundleDisplayName "Ashes of Heaven"
set_key LSApplicationCategoryType public.app-category.action-games

# The icon: Apple's format, made from the picture the other systems use.
icons="$ROOT/icon.iconset"
mkdir "$icons"
for size in 16 32 128 256; do
  sips -z $size $size "$HERE/../linux/ashes-of-heaven.png" --out "$icons/icon_${size}x$size.png" >/dev/null
  sips -z $((size * 2)) $((size * 2)) "$HERE/../linux/ashes-of-heaven.png" --out "$icons/icon_${size}x$size@2x.png" >/dev/null
done
mkdir -p "$GAME/Contents/Resources"
iconutil -c icns "$icons" -o "$GAME/Contents/Resources/AshesOfHeaven.icns"
rm -rf "$icons"
set_key CFBundleIconFile AshesOfHeaven.icns
# This one would win over the file.
plutil -remove CFBundleIconName "$plist" 2>/dev/null || true

# A Mac with one of Apple's processors starts nothing without a signature. This one names nobody,
# so macOS still asks the player to allow the game once.
xattr -cr "$GAME"
codesign --force --deep --sign - "$GAME" >&2
codesign --verify --deep --strict "$GAME" >&2

ln -s /Applications "$ROOT/Applications"
cat > "$ROOT/Read me first.txt" <<'EOF'
1. Drag "Ashes of Heaven" onto "Applications".
2. Open it from Applications. macOS says that it cannot check the game, because the game is not
   registered with Apple. Choose Done.
3. Open System Settings, Privacy & Security, scroll down to "Ashes of Heaven" and choose Open Anyway.
   This is needed only once.

For Macs with an M1 or a newer processor.

Ashes of Heaven uses Unreal(R) Engine. Unreal(R) is a trademark or registered trademark of
Epic Games, Inc. in the United States of America and elsewhere.
EOF

IMAGE="$OUTPUT/AshesOfHeaven-$VERSION-Mac.dmg"
rm -f "$IMAGE"
# On a busy machine the system still holds a new image now and then, and the next try works.
for try in 1 2 3 4; do
  hdiutil create -quiet -volname "Ashes of Heaven" -srcfolder "$ROOT" -fs HFS+ -format ULFO "$IMAGE" >&2 && break
  (( try < 4 )) || { echo "ERROR: hdiutil made no image." >&2; exit 1; }
  sleep $((try * 5))
done
echo "$IMAGE"
