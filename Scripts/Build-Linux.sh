#!/usr/bin/env bash
set -euo pipefail

# Compiles, cooks and packages the Linux x86_64 client. Runs on any Linux host with an installed
# UE 5.8, and on a GitHub-hosted runner through .github/workflows/linux-build.yml.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_FILE="$PROJECT_ROOT/AshesOfHeaven.uproject"
ENGINE_ROOT="${UE_ROOT:-/home/ue4/UnrealEngine}"
UAT="$ENGINE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
UBT="$ENGINE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh"
CLIENT_CONFIG="${CLIENT_CONFIG:-Shipping}"
if [[ "$CLIENT_CONFIG" != "Development" && "$CLIENT_CONFIG" != "Shipping" ]]; then
  echo "ERROR: CLIENT_CONFIG must be Development or Shipping." >&2
  exit 2
fi
if [[ "$CLIENT_CONFIG" == "Shipping" ]]; then
  OUTPUT_ROOT="${OUTPUT_ROOT:-$PROJECT_ROOT/Builds/Linux}"
else
  OUTPUT_ROOT="${OUTPUT_ROOT:-$PROJECT_ROOT/Builds/Linux-$CLIENT_CONFIG}"
fi

if [[ "$(uname -sm)" != "Linux x86_64" ]]; then
  echo "ERROR: Linux packaging must run on a Linux x86_64 host." >&2
  exit 2
fi
for required in "$UAT" "$UBT"; do
  [[ -x "$required" ]] || { echo "ERROR: $required not found. Set UE_ROOT to the installed Unreal Engine root." >&2; exit 2; }
done

# Clear the old package first, so a failed build cannot leave one behind that looks current.
rm -rf "${OUTPUT_ROOT:?}/Linux"
mkdir -p "$OUTPUT_ROOT"

echo "Building AshesOfHeaven Linux $CLIENT_CONFIG package..."
"$UBT" AshesOfHeavenEditor Linux Development "-project=$PROJECT_FILE" -WaitMutex -NoHotReload
bash "$SCRIPT_DIR/ci/author-missing-assets.sh" "$ENGINE_ROOT"
"$UBT" AshesOfHeaven Linux "$CLIENT_CONFIG" "-project=$PROJECT_FILE" -WaitMutex -NoHotReload
"$UAT" BuildCookRun \
  "-project=$PROJECT_FILE" -noP4 -unattended -utf8output \
  -platform=Linux "-clientconfig=$CLIENT_CONFIG" \
  -nobuild -cook -stage -pak -archive -prereqs -nodebuginfo \
  "-archivedirectory=$OUTPUT_ROOT/Linux"

# UE 5.8 archives straight into the folder it is given. Other versions add one named after the
# platform.
PACKAGE="$OUTPUT_ROOT/Linux"
if [[ ! -f "$PACKAGE/AshesOfHeaven.sh" && -f "$PACKAGE/Linux/AshesOfHeaven.sh" ]]; then
  mv "$PACKAGE" "$PACKAGE.nested"
  mv "$PACKAGE.nested/Linux" "$PACKAGE"
  rm -rf "$PACKAGE.nested"
fi
if [[ ! -f "$PACKAGE/AshesOfHeaven.sh" ]]; then
  echo "ERROR: no packaged game at $PACKAGE. The archive step wrote:" >&2
  find "$PACKAGE" -maxdepth 3 >&2
  exit 2
fi
# Not every version of the archive step keeps the executable bits.
chmod +x "$PACKAGE"/*.sh
find "$PACKAGE" -path '*/Binaries/Linux/*' -type f ! -name '*.*' -exec chmod +x {} +
find "$PACKAGE" -path '*/Binaries/Linux/*' -type f -name 'AshesOfHeaven*' ! -name '*.debug' ! -name '*.sym' -exec chmod +x {} +
install -m 755 "$SCRIPT_DIR/linux/play-low-spec.sh" "$PACKAGE/play-low-spec.sh"
echo "Linux output: $PACKAGE ($(du -sh "$PACKAGE" | cut -f1))"
