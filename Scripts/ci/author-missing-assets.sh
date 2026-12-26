#!/usr/bin/env bash
set -euo pipefail

# Makes the modelled meshes (Scripts/art) that are not in the repository yet. Needs the editor build
# of the project. Does nothing when they are all there.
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

[[ -n "$(missing)" ]] || { echo "All modelled meshes are present."; exit 0; }
echo "Creating the modelled meshes..."
AH_ONLY_MISSING=1 "$EDITOR" "$PROJECT_ROOT/AshesOfHeaven.uproject" -run=pythonscript "-script=$PROJECT_ROOT/Scripts/AuthorModelledMeshes.py" \
  -unattended -nop4 -nosplash -nullrhi -nosound -stdout -FullStdOutLogOutput || true
LEFT="$(missing)"
[[ -z "$LEFT" ]] || echo "::warning::Not created, the game runs without them: $(echo $LEFT)"
