#!/usr/bin/env bash
set -euo pipefail

# Puts our own people and the Hound where Scripts/AuthorPeople.py and Scripts/AuthorCreatures.py look for them.
# own-people.yml and own-hound.yml make them from the rules in Scripts/creatures/source and keep them for a few days.
# Only for trying them out: once they are approved they are stored in the repository, and this goes.
# Needs GH_TOKEN. Usage: fetch-own-people.sh <run of the people> <run of the Hound>

people="$1" hound="$2"
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
parcel="$(mktemp -d)"
get() {  # <run> <parcel> <folder>
  for try in 1 2 3 4; do
    gh run download "$1" -R "${GITHUB_REPOSITORY:-sarollahi/AshesOfHeaven}" -n "$2" -D "$3-$try" && { mv "$3-$try" "$3"; return; }
    sleep $((try * 10))
  done
  echo "::error::$2 could not be fetched from run $1."; exit 1
}

made=Scripts/people/made
for name in Lucian Maya Sael Ivo Survivor WalkerMan WalkerWoman; do
  get "$people" "figure-$name" "$parcel/$name"
  [[ -s "$parcel/$name/$name/$name.json.gz" ]] || { echo "::error::$name is not complete."; exit 1; }
  rm -f "$made/$name.json.gz" "$made/$name"_*            # the older body of the same name
  cp -r "$parcel/$name/." "$made/"
  echo "$name: $(du -sm "$made/$name" | cut -f1) MB"
done
# The Other Lucian and whoever else is still of the older kind stay as they are.
ls "$made"

to=Scripts/creatures/made/Hound
get "$hound" figure-Hound "$parcel/Hound"
mkdir -p "$to"
cp "$(dirname "$(find "$parcel/Hound" -name Hound.fbx)")"/* "$to/"
[[ -s "$to/Hound.json" ]] || { echo "::error::Hound.json is missing."; exit 1; }
rm -rf Content/Ashes/Enemies/Hound                       # the bought body would be taken for ours
echo "Hound: $(find "$to" -type f | wc -l) files, $(du -sm "$to" | cut -f1) MB"
