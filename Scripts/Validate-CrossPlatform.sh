#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
cd "$PROJECT_ROOT"
# shellcheck source=Scripts/ah-test-evidence.sh
source "$SCRIPT_DIR/ah-test-evidence.sh"

required=(
  "AshesOfHeaven.uproject"
  "Config/DefaultDeviceProfiles.ini"
  "Config/DefaultScalability.ini"
  "Docs/PLATFORM_MATRIX.md"
  "Docs/PERFORMANCE_BUDGETS.md"
  "Docs/BUILD_AND_INSTALL.md"
  "Scripts/Build-Windows.ps1"
  "Scripts/Build-Mac.sh"
  "Scripts/Build-Android.sh"
  "Scripts/Build-iOS.sh"
  "Scripts/Validate-PSO.py"
  "Scripts/Run-AutomationTests.sh"
  "Scripts/ah-test-evidence.sh"
  "Docs/automation-evidence.json"
  "Docs/shipping-evidence.json"
  "Docs/PSO_AND_SHADER_PIPELINE.md"
  # Material families asserted by AshesOfHeaven.LevelOne.UnrealMaterialContract. That test
  # needs an editor/commandlet; this check catches a deleted instance on any runner.
  "Content/Ashes/Materials/Instances/MI_Concrete_Wet.uasset"
  "Content/Ashes/Materials/Instances/MI_HumanMetal_Dark.uasset"
  "Content/Ashes/Materials/Instances/MI_CathedralMatter_Dark.uasset"
  "Content/Ashes/Materials/Instances/MI_VeilObsidian_Black.uasset"
  "Content/Ashes/Materials/Instances/MI_EmissiveGlyph_Cyan.uasset"
  "Content/Ashes/Materials/Instances/MI_Erebus_BannerCloth.uasset"
  "Content/Ashes/Materials/Instances/MI_Erebus_BannerEmblem.uasset"
  "Content/Ashes/Materials/Instances/MI_Erebus_CathedralSilhouette.uasset"
)
for file in "${required[@]}"; do
  [[ -f "$file" ]] || { echo "ERROR: missing required cross-platform file: $file" >&2; exit 1; }
done

# A scan that did not run must never be reported as a clean scan. This was `if rg ...; then`
# and ubuntu-latest has no rg: the 127 exit reads as "the pattern matched nothing", so the gate
# reported clean having never looked. grep is in every image, and its status is checked
# explicitly - 1 is "no matches" and passes, anything above that means the scan itself broke.
raw="$(mktemp)"
leaks="$(mktemp)"
set +e
grep -rEn --include='*.cpp' --include='*.h' \
  'PLATFORM_(WINDOWS|MAC|ANDROID|IOS)|WIN32|Windows\.h|\\\\' \
  Source >"$raw"
scan=$?
set -e
if (( scan > 1 )); then
  echo "ERROR: the platform leak scan did not run (grep exited $scan)" >&2
  exit 1
fi
grep -v '/Platform/' "$raw" >"$leaks" || true
if [[ -s "$leaks" ]]; then
  echo "ERROR: platform-specific gameplay dependency found outside Source/.../Platform:" >&2
  cat "$leaks" >&2
  exit 1
fi

if find . -type f \( -name '*.p12' -o -name '*.mobileprovision' -o -name '*.keystore' -o -name '*.jks' \) \
  -not -path './Intermediate/*' -not -path './Saved/*' | grep -q .; then
  echo "ERROR: signing material must never be committed to the project." >&2
  exit 1
fi

for script in Scripts/Build-Mac.sh Scripts/Build-Linux.sh Scripts/Build-Android.sh Scripts/Build-iOS.sh \
  Scripts/Run-AutomationTests.sh Scripts/ci/*.sh Scripts/linux/*.sh; do
  bash -n "$script"
done
python3 Scripts/Validate-PSO.py config --all-platforms

# Every python test in the tree, so adding one gates the PR without touching this script.
# Deliberately NOT `unittest discover`: test_safe_extract.py is plain asserts with no TestCase,
# so discover imports it, finds nothing to run, and reports success having skipped its checks.
# Each file runs standalone and exits non-zero when it fails.
for test in Scripts/tests/test_*.py; do
  echo "== $test"
  python3 "$test"
done
# The tests of the game need the editor of Unreal Engine. The Linux test build runs them on GitHub, and
# Scripts/ci/check-game-tests.sh is where a pull request asks for their result. What a developer's
# computer recorded in Docs/ is only mentioned here: it proves something about the code it was made
# with, and nothing about newer code.
echo "== recorded results"
python3 - "$(ah_inputs_hash)" "$AH_EVIDENCE_FILE" "$AH_SHIPPING_EVIDENCE_FILE" <<'PYEVIDENCE'
import json, pathlib, sys

for path in map(pathlib.Path, sys.argv[2:]):
    try:
        record = json.loads(path.read_text())
        current = record["inputs_hash"] == sys.argv[1]
    except (OSError, ValueError, KeyError) as error:
        sys.exit(f"ERROR: cannot read {path}: {error}")
    print(f"{path} ({record.get('host', 'unknown host')}) is about {'this' if current else 'an older'} version of the game.")
PYEVIDENCE

echo "Cross-platform source/config validation passed. Platform binaries remain evidence-gated in Docs/PLATFORM_MATRIX.md."
