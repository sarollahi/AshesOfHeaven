#!/usr/bin/env bash
set -euo pipefail

# Makes the assets that are not in the repository yet: the stain material, the sounds of new recordings,
# the people (Scripts/people, fetched by fetch-people.sh) and the modelled meshes (Scripts/art).
# Needs the editor build of the project. Does nothing when they are all there.
# Usage: author-missing-assets.sh <engine root>

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
EDITOR="$1/Engine/Binaries/Linux/UnrealEditor-Cmd"

missing() {
  python3 - "$PROJECT_ROOT" <<'PY'
import glob, gzip, json, os, sys
for source in glob.glob(os.path.join(sys.argv[1], "Scripts/art/*.json.gz")):
    with gzip.open(source, "rt") as handle:
        kit = json.load(handle)
    for name in kit["pieces"]:
        path = kit["folder"].replace("/Game/", "Content/", 1) + "/" + kit["prefix"] + name + ".uasset"
        if not os.path.exists(os.path.join(sys.argv[1], path)):
            print(path)
PY
}

run_script() {
  "$EDITOR" "$PROJECT_ROOT/AshesOfHeaven.uproject" -run=pythonscript "-script=$PROJECT_ROOT/Scripts/$1" \
    -unattended -nop4 -nosplash -nullrhi -nosound -stdout -FullStdOutLogOutput || true
}

STAIN="$PROJECT_ROOT/Content/Ashes/Materials/M_AHSoftStain.uasset"
if [[ ! -f "$STAIN" ]]; then
  echo "Creating the stain material..."
  run_script AuthorStainMaterial.py
  [[ -f "$STAIN" ]] || echo "::warning::Not created, the game hides its stains without it: $STAIN"
fi

if [[ -n "$(python3 "$PROJECT_ROOT/Scripts/voices/recordings.py")" ]]; then
  echo "Importing the voices..."
  rm -f "$PROJECT_ROOT/Saved/voices-imported.txt"
  run_script ImportDialogueVoices.py
  [[ -f "$PROJECT_ROOT/Saved/voices-imported.txt" ]] || echo "::warning::Not all voices were imported, some lines are still the old recordings."
fi

if [[ -n "$(python3 "$PROJECT_ROOT/Scripts/people/missing.py")" && -d "$PROJECT_ROOT/Saved/People" ]]; then
  echo "Creating the people..."
  AH_PEOPLE_FOLDER="$PROJECT_ROOT/Saved/People" run_script AuthorPeople.py
  NOBODY="$(python3 "$PROJECT_ROOT/Scripts/people/missing.py")"
  [[ -z "$NOBODY" ]] || echo "::warning::Not created, mannequins stand in for them: $(echo $NOBODY)"
fi

[[ -n "$(missing)" ]] || { echo "All modelled meshes are present."; exit 0; }
echo "Creating the modelled meshes..."
AH_ONLY_MISSING=1 run_script AuthorModelledMeshes.py
LEFT="$(missing)"
[[ -z "$LEFT" ]] || echo "::warning::Not created, the game runs without them: $(echo $LEFT)"
