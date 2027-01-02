#!/usr/bin/env bash
set -euo pipefail

# Makes our own aliens from nothing but the rules in these folders.
#   make.sh model <alien>                                 sculpts, light model, layout, bones, movements
#   make.sh skin <alien> <set>:<slot>:<dots> ...          the pictures of the skin
#   make.sh finish <alien> <folder>                       put together, for the game, and checked
#   make.sh photos <alien> <folder> <width> <samples> <view[:Clip:picture]> ...
# <alien> is pilgrim, crawler or giant. BLENDER is the program (5.2 or newer), HANDS the number of processors.
# COARSE=3 sculpts three times coarser: only to try out whether everything runs.

cd "$(dirname "${BASH_SOURCE[0]}")/../.."
: "${BLENDER:?set it to the blender program}"
PY="$(find "$(dirname "$BLENDER")" -path '*/python/bin/python3.*' | head -1)"; PYTHONPATH="$(find "$(dirname "$BLENDER")" -path '*/scripts/modules' -type d | head -1)"
export LC_ALL=C PY PYTHONPATH OMP_NUM_THREADS=1 HANDS="${HANDS:-$(nproc)}"
what="$1" alien="$2"; shift 2; name="$(tr '[:lower:]' '[:upper:]' <<<"${alien:0:1}")${alien:1}"; export CREATURE="$PWD/$alien"
inside() { # <script> <arguments>...
  local script="$1" log; shift; log="$(mktemp)"
  "$BLENDER" -b --factory-startup -noaudio --python-exit-code 1 -P "$script" -- "$@" >"$log" 2>&1 || { tail -n 40 "$log" >&2; return 1; }
  grep -E "^(LOW|LAYOUT|BOUND|without|BAKED|ASSEMBLED|CLIP|figure|PICTURE|FILMED|EXPORT|CHECK)" "$log" || true
}
together() { # runs its arguments side by side and fails when one of them does
  local all=() one bad=0; for one in "$@"; do bash -c "set -e; $one" & all+=($!); done
  for one in "${all[@]}"; do wait "$one" || bad=1; done; return "$bad"
}
size() { awk -v a="$1" -v b="${COARSE:-1}" 'BEGIN { printf "%.5f", a * b }'; }
sculpt() { echo "TRY=${3:-} '$PY' $alien/make.py $1 $(size "$2")"; }          # with -low: a calmer one, from which the light model is made

case "$what" in
  model)
    export OMP_NUM_THREADS=2; clips="'$PY' $alien/moves.py"
    case "$alien" in
      pilgrim) sets="body armor cloth"; fine=(flesh face)
        together "$(sculpt flesh .002)" "$(sculpt face .0011); '$PY' $alien/make.py rest"
        together "$(sculpt mask .0016); $(sculpt flesh .0034 -low)" "$(sculpt plates .0016)"; fine+=(flesh-low) ;;
      crawler) sets="trunk arms hard"; fine=(flesh head arm1 arm2)
        together "$(sculpt flesh .0021); $(sculpt arm1 .0012)" "$(sculpt head .0011); $(sculpt arm2 .0012)"
        together "$(sculpt hood .0013)" "$(sculpt hard .0016)" ;;
      giant) sets="trunk hard strands"; fine=(flesh)
        "$PY" giant/make.py flesh .012; mv giant/parts-flesh.pkl giant/parts-warm.pkl
        together "$(sculpt flesh .0024); $(sculpt flesh .0046 -low)" "$(sculpt plates .0026); '$PY' $alien/make.py hard; '$PY' $alien/make.py strands"; fine+=(flesh-low) ;;
    esac
    files=(); for f in "${fine[@]}"; do files+=("$alien/parts-$f.pkl"); done; "$PY" pilgrim/tidy.py "${files[@]}"
    export -f inside; export BLENDER alien
    together "$clips" "for s in $sets; do inside $alien/low.py \$s; done"
    jobs=(); for s in $sets; do jobs+=("inside pilgrim/layout.py $s"); done; together "${jobs[@]}"
    [[ "$alien" != pilgrim ]] || inside pilgrim/rig.py ;;
  skin)
    mkdir -p "$alien/maps"
    for one in "$@"; do IFS=: read -r set slot dots <<<"$one"; ONLY="$slot" inside "$alien/skin.py" "$set" "$dots" color orm normal; done ;;
  finish)
    mkdir -p "$1"; to="$(cd "$1" && pwd)"; inside pilgrim/kit/assemble.py "$CREATURE" "$name"
    case "$alien" in pilgrim) game=Stalker extra=Prayer ;; crawler) game=Spider extra=Reveal ;; giant) game=Teuthisan extra=Reveal ;; esac
    export_="$(mktemp --suffix=.py)"; sed "s/^CLIPS = (\(.*\))\$/CLIPS = (\1, \"$extra\")/" ../export_creature.py >"$export_"; grep -q "$extra" "$export_"          # one movement more than the others have
    "$BLENDER" -b -noaudio --python-exit-code 1 "$CREATURE/$name.blend" -P "$export_" -- "$game" "$to" | grep EXPORT
    inside ../check_export.py "$CREATURE/$name.blend" "$game" "$to"
    mkdir -p "$alien/out"; cp "$to"/*.fbx "$alien/out/"; python3 pilgrim/kit/deliver.py "$CREATURE" "$name"; cp "$alien"/out/* "$to/" ;;
  photos) to="$1" width="$2" samples="$3"; shift 3; mkdir -p "$to"; inside pilgrim/kit/shoot.py "$CREATURE" "$name" "$(cd "$to" && pwd)" "$width" "$samples" "$@" ;;
  *) sed -n 4,11p "$0"; exit 2 ;;
esac
