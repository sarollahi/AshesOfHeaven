#!/usr/bin/env bash
set -euo pipefail

# Puts our own aliens where Scripts/AuthorCreatures.py looks for them. They are made by own-aliens.yml
# from the rules in Scripts/creatures/source and kept with that run for a few days. Only for trying them
# out: once they are approved they belong into Scripts/creatures/made like everybody else, and this goes.
# Needs GH_TOKEN. Usage: fetch-own-aliens.sh <number of the run>

run="$1"
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
parcel="$(mktemp -d)"
for pair in pilgrim:Stalker crawler:Spider giant:Teuthisan; do
  alien="${pair%%:*}" game="${pair##*:}" to="Scripts/creatures/made/${pair##*:}"
  for try in 1 2 3 4; do
    gh run download "$run" -R "${GITHUB_REPOSITORY:-sarollahi/AshesOfHeaven}" -n "alien-$alien" -D "$parcel/$alien-$try" && break
    [[ "$try" != 4 ]] || { echo "::error::$game could not be fetched from run $run."; exit 1; }
    sleep $((try * 10))
  done
  (cd "$parcel/$alien-$try/out" && md5sum --quiet -c sums.txt)
  mkdir -p "$to"
  cp "$parcel/$alien-$try"/out/* "$to/"
  # The bought body of the same name would be taken for ours. Git has it.
  if [[ -n "$(git ls-files "Content/Ashes/Enemies/$game")" ]]; then git rm -rq --cached "Content/Ashes/Enemies/$game" && mv "Content/Ashes/Enemies/$game" "$parcel/old-$game"; fi
  echo "$game: $(find "$to" -type f | wc -l) files, $(du -sm "$to" | cut -f1) MB"
done
