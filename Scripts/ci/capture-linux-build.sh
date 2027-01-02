#!/usr/bin/env bash
set -euo pipefail

# Starts a packaged Linux build on a virtual screen with software Vulkan and photographs it.
# Usage: capture-linux-build.sh <package folder> <output folder>

PACKAGE="$(cd "$1" && pwd)"
mkdir -p "$2"
OUTPUT="$(cd "$2" && pwd)"
SAVED="$PACKAGE/AshesOfHeaven/Saved"

sudo apt-get update -qq
sudo apt-get install -y -qq xvfb xdotool imagemagick mesa-vulkan-drivers >/dev/null

Xvfb :99 -screen 0 1280x720x24 >/dev/null 2>&1 &
XVFB=$!
GAME=""
stop() {
  [[ -z "$GAME" ]] || kill -- "-$GAME" 2>/dev/null || true
}
# The game first and then its screen: without one it reports a crash that never happened.
trap 'finish; kill "$XVFB" 2>/dev/null || true' EXIT
export DISPLAY=:99
sleep 2

status=0

# start <scene> <quality> <width> <height> [game arguments]
start() {
  scene="$1"
  local quality="$2" width="$3" height="$4"
  shift 4
  # Its own process group, so the game goes down with the script that started it. Line by line,
  # because the game leaves the last lines of its log in memory until there are enough of them.
  AH_SOFTWARE_VULKAN=1 AH_QUALITY="$quality" AH_WIDTH="$width" AH_HEIGHT="$height" \
    setsid stdbuf -oL "$PACKAGE/play-low-spec.sh" -nosound "$@" >"$OUTPUT/$scene.log" 2>&1 &
  GAME=$!
}

alive() {
  kill -0 "$GAME" 2>/dev/null && return 0
  echo "::warning::The game stopped by itself during the $scene run. See $scene.log."
  status=1
  return 1
}

finish() {
  stop
  wait "$GAME" 2>/dev/null || true
  GAME=""
}

photograph() { import -window root "$OUTPUT/$scene-$1.png"; }

# wait_for <seconds> <file the game writes>
wait_for() {
  local end=$((SECONDS + $1))
  while (( SECONDS < end )) && [[ ! -s "$2" ]]; do
    kill -0 "$GAME" 2>/dev/null || break
    sleep 3
  done
  sleep 3
}

# wait_log <seconds> <text the game writes to its log>
wait_log() {
  local end=$((SECONDS + $1))
  while (( SECONDS < end )); do
    grep -aqF "$2" "$OUTPUT/$scene.log" && return 0
    kill -0 "$GAME" 2>/dev/null || break
    sleep 1
  done
  echo "::warning::'$2' was not seen in the $scene run."
  status=1
  return 1
}

# What the oldest supported computer shows: everything turned down.
start menu 0 960 540
sleep 80
alive && photograph 1
finish

# The story a new game opens with: the game photographs every scene itself. Afterwards the first
# spoken line of the game has to follow, or a player would be left in front of a black screen.
start opening 1 960 540 -MenuCapture=Opening -benchmark -fps=3
end=$((SECONDS + 330))
until (( SECONDS > end )) || { grep -q "opening finished" "$OUTPUT/opening.log" && grep -q "line sequence=Ch01_ErebusOpeningBriefing" "$OUTPUT/opening.log"; }; do
  kill -0 "$GAME" 2>/dev/null || break
  sleep 2
done
if alive; then
  after="$(sed -n '/opening finished/,$p' "$OUTPUT/opening.log" | tr -d '\0')"
  if ! grep -q "line sequence=Ch01_Opening index=0" <<<"$after"; then
    echo "::warning::The opening story did not lead into the first spoken line. See opening.log."
    status=1
  fi
fi
finish
cp "$SAVED"/Opening_*.png "$OUTPUT/" 2>/dev/null || echo "::warning::The opening story left no pictures."

# The scenes that end the six levels and the chapter: the game plays them one after another and
# photographs each itself, those filmed in the level twice.
start endings 1 960 540 -MenuCapture=Endings -benchmark -fps=5
wait_log 420 "endings finished" || true
finish
cp "$SAVED"/Ending_*.png "$OUTPUT/" 2>/dev/null || echo "::warning::The endings left no pictures."

# F9 stands in for beating the first attack, which would take a player here, and F10 for losing.
start field 0 960 540 -NoFrontEnd -EndScenes -PhotographFall "-ExecCmds=setbind F9 ChapterSkipStage 3, setbind F10 ChapterKillPlayer"
wait_log 110 "[Levels] begin level=1" && { sleep 3; photograph level; }
sleep 12
if alive; then
  photograph 1
  # Without a window manager nothing has the keyboard until it is told to.
  xdotool search --onlyvisible --name Ashes windowfocus --sync 2>/dev/null || true
  # The key does nothing until the map is drawn, and while the map is open the other keys do nothing.
  if wait_log 90 "[Map] ready"; then
    xdotool keydown m sleep 1 keyup m
    wait_log 30 "[Map] opened" && { sleep 6; photograph map; xdotool keydown m sleep 1 keyup m; wait_log 30 "[Map] closed" || true; }
  fi
  sleep 2
  xdotool keydown F9 sleep 1 keyup F9
  wait_log 40 "level end started level=1" && { sleep 4; photograph level-done; }
  wait_log 60 "[Levels] begin level=2" && { sleep 3; photograph level-next; }
  sleep 6
  xdotool keydown F10 sleep 1 keyup F10
  wait_log 40 "fall started level=2" || true
  # Afterwards the game goes on at the checkpoint, not in the main menu.
  wait_log 90 "back in the level after a reload" && { sleep 20; photograph after-fall; }
fi
finish

# Every frame counts as a tenth of a second however long it takes to draw, so slow drawing cannot
# skip the moments these scenes are about.
start enemies 1 960 540 -NoFrontEnd -ArtTarget=Enemies -ArtShoot -benchmark -fps=10
wait_for 260 "$SAVED/EnemyDeath_4.png"
alive || true
finish

# place <scene> <quality> <seconds> <target> [game arguments]
place() {
  local name="$1" quality="$2" seconds="$3" picture="$SAVED/ArtTarget_$4.png" target="$4"
  shift 4
  rm -f "$picture"
  start "$name" "$quality" 960 540 -NoFrontEnd "-ArtTarget=$target" -benchmark -fps=4 "$@"
  wait_for "$seconds" "$picture"
  if [[ -s "$picture" ]]; then
    cp "$picture" "$OUTPUT/$name.png"
  else
    { alive && photograph 1; } || true
  fi
  finish
}
place station 1 130 Transit
place cathedral 1 130 Cathedral
place battlefield 1 130 Erebus -ArtCam=6300,-100,170,-2,0
place stair 1 130 Erebus -ArtCam=10800,0,170,6,0
# The first attack. Pictures alone would not show that nobody came: the street looks right without them.
# The game lists where everybody stands 7, 15 and 25 seconds in, to see that they also attack.
place attack 1 130 Battle -csvCaptureFrames=100000 \
  "-csvExecCmds=3:SetGodMode 1,28:getall CapsuleComponent RelativeLocation,60:getall CapsuleComponent RelativeLocation,100:getall CapsuleComponent RelativeLocation"
if ! grep -aqF "[EncounterDirector] spawn encounter=Erebus_DefensiveLine" "$OUTPUT/attack.log"; then
  echo "::warning::No enemy of the first attack appeared. See attack.log."
  status=1
elif ! python3 "$(dirname "$0")/check-enemies-move.py" "$OUTPUT/attack.log"; then
  status=1
fi
# The street as a real graphics card would show it.
place street 3 330 Erebus

cp "$SAVED"/EnemyLineup.png "$SAVED"/EnemyDeath_*.png "$SAVED"/Fall_*.png "$OUTPUT/" 2>/dev/null || true
ls -la "$OUTPUT"
exit "$status"
