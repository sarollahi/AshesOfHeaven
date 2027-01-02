#!/usr/bin/env bash
set -euo pipefail

# Makes our own figures from nothing but the rules in this folder.
#   make.sh hound [dots]                        the Hound: body, pictures, bones, movements
#   make.sh person <Name> [dots]                one of the people
#   make.sh game hound|<Name> <folder>          what the game gets of them
#   make.sh film <a|b> <from> <to> <folder> [samples]   pictures of the Hound's film
#   make.sh photos <Name> <folder> [samples]    photos of a person
# BLENDER is the program (5.2 or newer), HANDS the number of processors to paint with.

cd "$(dirname "${BASH_SOURCE[0]}")"
: "${BLENDER:?set it to the blender program}"
PY="$(find "$(dirname "$BLENDER")" -path '*/python/bin/python3.*' | head -1)"
export OMP_NUM_THREADS=1 HANDS="${HANDS:-$(nproc)}"
inside() { # <script> <arguments>...
  local script="$1" log; shift; log="$(mktemp)"
  "$BLENDER" -b --factory-startup -noaudio --python-exit-code 1 -P "$script" -- "$@" >"$log" 2>&1 || { tail -n 40 "$log" >&2; return 1; }
  grep -E "^(MESH|RIG|MOVE|EXPORT|CHECK|FILM|PHOTO)" "$log" || true
}
together() { # runs its arguments side by side and fails when one of them does
  local all=() one bad=0; for one in "$@"; do bash -c "$one" & all+=($!); done
  for one in "${all[@]}"; do wait "$one" || bad=1; done; return "$bad"
}
export PY; mkdir -p hound/made people/made

case "$1" in
  hound)
    dots="${2:-4096}"
    together '"$PY" hound/fields.py flesh' '"$PY" hound/fields.py plates' '"$PY" hound/fields.py teeth' '"$PY" hound/fields.py head'
    for part in body head hard; do inside hound/mesh.py "$part"; done
    for part in head body; do "$PY" hound/paint.py "$part" "$dots"; done
    "$PY" hound/paint.py hard $(( dots / 2 ))
    inside hound/rig.py; inside hound/move.py ;;
  person)
    name="$2" dots="${3:-4096}"
    "$PY" people/teeth.py
    "$PY" people/made.py "$name" head & head=$!
    "$PY" people/made.py "$name" suit; wait "$head"
    "$PY" people/hair.py "$name"
    for part in head suit plates; do inside people/mesh.py "$name" "$part"; done
    inside people/mesh_mouth.py
    for part in head suit plates; do "$PY" people/paint_person.py "$name" "$part" "$dots"; done
    "$PY" people/paint_mouth.py; "$PY" people/join.py "$name" ;;
  game)
    if [[ "$2" == hound ]]; then
      mkdir -p "$3"; to="$(cd "$3" && pwd)"; python3 give.py hound/made "" Hound "$to" head=4096 body=4096 hard=2048
      "$BLENDER" -b -noaudio --python-exit-code 1 "$PWD/hound/made/hound_moves.blend" -P ../export_creature.py -- Hound "$to" | grep EXPORT
      inside ../check_export.py "$PWD/hound/made/hound_moves.blend" Hound "$to"
    else python3 people/pictures.py "$3" "$2"; fi ;;
  film) inside hound/film.py "$2" "$5" 1920 1080 "${6:-64}" "$3" "$4" ;;
  photos)
    name="$2" to="$3" samples="${4:-96}"; mkdir -p "$to"
    "$PY" people/shots.py "$name" | while read -r what eye at lens light; do
      inside people/studio.py "$name" "$to/$name-$what.png" 1920 1080 "$samples" "$eye" "$at" "$lens" "$light" </dev/null
    done ;;
  *) sed -n 4,12p "$0"; exit 2 ;;
esac
