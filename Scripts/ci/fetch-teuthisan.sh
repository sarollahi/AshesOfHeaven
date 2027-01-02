#!/usr/bin/env bash
set -euo pipefail

# Puts the big alien, the Teuthisan, into the project before the game is built. It is by Aaron Sims
# Creative, from Fab. Its licence allows it inside the finished game, but its files must not be public,
# so they are in a private store and not in this repository.
# Needs GH_TOKEN, a token that may read the store. Without one the game sends another enemy instead.
# Usage: fetch-teuthisan.sh

STORE="${STORE:-AA-Box/ashes-of-heaven-engine}"
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
BODY=Content/Characters/Teuthisan/Rig/SKM_Teuthisan_rig_v001.uasset
if [[ -f Scripts/creatures/made/Teuthisan/Teuthisan.json ]]; then
  echo "Our own alien takes its place."
  exit 0
fi
if [[ -f "$BODY" ]]; then
  echo "The Teuthisan is here already."
  exit 0
fi
if [[ -z "${GH_TOKEN:-}" ]]; then
  echo "::notice::The game is built without the Teuthisan, another enemy stands in for it. Add the secret STORE_TOKEN to include it."
  exit 0
fi

parcel="Saved/teuthisan"
mkdir -p "$parcel"
trap 'rm -rf "$parcel"' EXIT
for try in 1 2 3 4; do
  gh release download teuthisan -R "$STORE" -D "$parcel" --clobber && break
  [[ "$try" != 4 ]] || { echo "::error::The Teuthisan could not be fetched. Has the secret STORE_TOKEN expired?"; exit 1; }
  sleep $((try * 10))
done
if command -v sha256sum >/dev/null; then sum=(sha256sum); else sum=(shasum -a 256); fi
[[ "$("${sum[@]}" < "$parcel/teuthisan.tar.zst" | cut -d' ' -f1)" == "$(tr -d '\r\n' < "$parcel/teuthisan.sha256")" ]] || { echo "::error::The files of the Teuthisan arrived damaged."; exit 1; }
zstd -dc "$parcel/teuthisan.tar.zst" | tar -xf -
[[ -f "$BODY" ]] || { echo "::error::The Teuthisan has no body."; exit 1; }
echo "The Teuthisan is in the project: $(find Content/Characters/Teuthisan -name '*.uasset' | wc -l | tr -d ' ') files, $(du -sm Content/Characters/Teuthisan | cut -f1) MB."
