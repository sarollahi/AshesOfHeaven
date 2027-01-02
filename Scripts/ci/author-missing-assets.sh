#!/usr/bin/env bash
set -euo pipefail

# Makes the assets that are not in the repository yet: the stain material, the sounds of new recordings,
# the rendered pictures of the story (Scripts/art/pictures), the people (Scripts/people/made, a third of the
# size of their meshes, which are therefore not stored), our own creatures (Scripts/creatures/made) and the
# modelled meshes (Scripts/art).
# Needs the editor build of the project. Does nothing when they are all there.
# Usage: author-missing-assets.sh <engine root>

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
case "$(uname -s)" in
  Darwin) EDITOR="$1/Engine/Binaries/Mac/UnrealEditor-Cmd" ;;
  MINGW*)
    EDITOR="$1/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    PROJECT_ROOT="$(cygpath -m "$PROJECT_ROOT")"
    python3() { python "$@" | tr -d '\r'; }
    ;;
  *) EDITOR="$1/Engine/Binaries/Linux/UnrealEditor-Cmd" ;;
esac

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

# -skipminspeccheck: otherwise the editor asks with a window whether to run on a weak Mac.
run_script() {
  "$EDITOR" "$PROJECT_ROOT/AshesOfHeaven.uproject" -run=pythonscript "-script=$PROJECT_ROOT/Scripts/$1" \
    -unattended -nop4 -nosplash -nullrhi -nosound -stdout -FullStdOutLogOutput -skipminspeccheck || true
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

pictures() {
  local file name
  for file in "$PROJECT_ROOT"/Scripts/art/pictures/*; do
    name="$(basename "$file")"
    [[ -f "$PROJECT_ROOT/Content/Ashes/Story/T_${name%.*}.uasset" ]] || echo "$name"
  done
}

if [[ -n "$(pictures)" ]]; then
  echo "Importing the pictures of the story..."
  run_script AuthorStoryPictures.py
  WITHOUT="$(pictures)"
  [[ -z "$WITHOUT" ]] || echo "::warning::Not imported, the story is black there: $(echo $WITHOUT)"
fi

if [[ -n "$(python3 "$PROJECT_ROOT/Scripts/people/missing.py")" ]]; then
  echo "Creating the people..."
  AH_PEOPLE_FOLDER="$PROJECT_ROOT/Scripts/people/made" run_script AuthorPeople.py
  NOBODY="$(python3 "$PROJECT_ROOT/Scripts/people/missing.py")"
  [[ -z "$NOBODY" ]] || echo "::warning::Not created, mannequins stand in for them: $(echo $NOBODY)"
fi

if [[ -n "$(python3 "$PROJECT_ROOT/Scripts/creatures/missing.py")" ]]; then
  echo "Creating the creatures..."
  run_script AuthorCreatures.py
  run_script AuthorEnemyDefinitions.py
  ABSENT="$(python3 "$PROJECT_ROOT/Scripts/creatures/missing.py")"
  [[ -z "$ABSENT" ]] || echo "::warning::Not created, the game cannot send them: $(echo $ABSENT)"
fi

[[ -n "$(missing)" ]] || { echo "All modelled meshes are present."; exit 0; }
echo "Creating the modelled meshes..."
AH_ONLY_MISSING=1 run_script AuthorModelledMeshes.py
LEFT="$(missing)"
[[ -z "$LEFT" ]] || echo "::warning::Not created, the game runs without them: $(echo $LEFT)"
