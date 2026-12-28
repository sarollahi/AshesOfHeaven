#!/usr/bin/env bash
set -euo pipefail

# Puts a packaged Mac game into a disk image, from which it is dragged into Applications.
# Usage: make-installer.sh <AshesOfHeaven.app> <version> <output folder>
# Prints the path of the image. Needs a Mac.
#
# AH_SIGN_IDENTITY names a Developer ID certificate, and AH_NOTARY_KEY, AH_NOTARY_KEY_ID and
# AH_NOTARY_ISSUER the App Store Connect key with which Apple checks the game (signing-keychain.sh
# sets them on GitHub). Without them the game works too, but the player has to allow it once.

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
cp "$HERE/../../Build/NOTICE.txt" "$GAME/Contents/Resources/NOTICE.txt"
# This one would win over the file.
plutil -remove CFBundleIconName "$plist" 2>/dev/null || true

sign() {
  local try
  if [[ -z "${AH_SIGN_IDENTITY:-}" ]]; then
    # A Mac with one of Apple's processors starts nothing without a signature. This one names nobody.
    codesign --force --sign - "$1" >&2
    return
  fi
  # Apple's clock, which has to confirm the time, does not always answer.
  for try in 1 2 3 4; do
    codesign --force --options runtime --timestamp --sign "$AH_SIGN_IDENTITY" "$1" >&2 && return
    sleep $((try * 5))
  done
  return 1
}
check_by_apple() { # check_by_apple <file to send> <file that gets the proof>
  local answer
  answer="$(xcrun notarytool submit "$1" --key "$AH_NOTARY_KEY" --key-id "$AH_NOTARY_KEY_ID" --issuer "$AH_NOTARY_ISSUER" \
    --wait --timeout 90m --output-format json)" || true
  if [[ "$(plutil -extract status raw -o - - <<< "$answer" 2>/dev/null)" != Accepted ]]; then
    echo "$answer" >&2
    xcrun notarytool log "$(plutil -extract id raw -o - - <<< "$answer")" --key "$AH_NOTARY_KEY" --key-id "$AH_NOTARY_KEY_ID" --issuer "$AH_NOTARY_ISSUER" >&2 || true
    echo "ERROR: Apple did not accept $(basename "$2")." >&2
    exit 1
  fi
  xcrun stapler staple -q "$2" >&2
  echo "Apple has checked $(basename "$2")." >&2
}

# From the inside out: first every program and library, then the app around them.
xattr -cr "$GAME"
while IFS= read -r -d '' file; do
  if [[ "$(file -b "$file")" == Mach-O* ]]; then sign "$file"; fi
done < <(find "$GAME/Contents" -type f -print0)
sign "$GAME"
codesign --verify --deep --strict "$GAME" >&2
if [[ -n "${AH_SIGN_IDENTITY:-}" ]]; then
  ditto -c -k --keepParent "$GAME" "$ROOT/game.zip"
  check_by_apple "$ROOT/game.zip" "$GAME"
  rm "$ROOT/game.zip"
fi

ln -s /Applications "$ROOT/Applications"
{
  echo '1. Drag "Ashes of Heaven" onto "Applications".'
  if [[ -n "${AH_SIGN_IDENTITY:-}" ]]; then
    echo '2. Open it from Applications.'
  else
    cat <<'EOF'
2. Open it from Applications. macOS says that it cannot check the game, because the game is not
   registered with Apple. Choose Done.
3. Open System Settings, Privacy & Security, scroll down to "Ashes of Heaven" and choose Open Anyway.
   This is needed only once.
EOF
  fi
  cat <<'EOF'

For Macs with an M1 or a newer processor.

Ashes of Heaven uses Unreal(R) Engine. Unreal(R) is a trademark or registered trademark of
Epic Games, Inc. in the United States of America and elsewhere.
EOF
} > "$ROOT/Read me first.txt"

IMAGE="$OUTPUT/AshesOfHeaven-$VERSION-Mac.dmg"
rm -f "$IMAGE"
# On a busy machine the system still holds a new image now and then, and the next try works.
for try in 1 2 3 4; do
  hdiutil create -quiet -volname "Ashes of Heaven" -srcfolder "$ROOT" -fs HFS+ -format ULFO "$IMAGE" >&2 && break
  (( try < 4 )) || { echo "ERROR: hdiutil made no image." >&2; exit 1; }
  sleep $((try * 5))
done
if [[ -n "${AH_SIGN_IDENTITY:-}" ]]; then
  codesign --timestamp --sign "$AH_SIGN_IDENTITY" "$IMAGE" >&2
  check_by_apple "$IMAGE" "$IMAGE"
fi
echo "$IMAGE"
