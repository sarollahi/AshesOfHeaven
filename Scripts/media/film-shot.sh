#!/usr/bin/env bash
set -euo pipefail

# Films one shot of the README trailer with a packaged Development game, drawn on the processor.
# The shots "display" and "map" are single pictures for the README, with everything a player sees.
# Usage: film-shot.sh <shot> <game folder> <output folder>
# The picture is drawn larger than Full HD and made smaller afterwards, which gives smooth edges.

SHOT="$1" GAME="$(cd "$2" && pwd)" HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$3"; OUT="$(cd "$3" && pwd)"
# PREVIEW=scene draws small and with few pictures, to see who stands where. Fights go by the number
# of the picture and need all of them: PREVIEW=fight.
case "${PREVIEW:-}" in
  scene) WIDTH=1280 HEIGHT=720 QUALITY=2 RATE=12 ;;
  fight) WIDTH=1280 HEIGHT=720 QUALITY=2 ;;
  photo) WIDTH=3840 HEIGHT=2160 ;;  # single pictures, drawn in 4K and made smaller
  look) RATE=4 ;;  # full size and quality, only a few pictures
esac
WIDTH="${WIDTH:-2560}" HEIGHT="${HEIGHT:-1440}" QUALITY="${QUALITY:-3}" RATE="${RATE:-24}" post="$QUALITY" extra=()

# Everything happens by the number of the picture, so a shot is the same every time.
fight="3:SetGodMode 1,3:SetInfiniteAmmo 1,4:DestroyAll AHHumanSoldierCharacter,7:DestroyAll AHHumanSoldierCharacter,8:slomo 4"
shoot() { # <pictures the trigger is held> <picture>...
  local held="$1" at; shift
  for at in "$@"; do commands+=",$at:Input.+key LeftMouseButton,$((at + held)):Input.-key LeftMouseButton"; done
}
commands="1:r.Streaming.FullyLoadUsedTextures 1,1:r.Streaming.FramesForFullUpdate 1,2:r.SetRes ${WIDTH}x${HEIGHT}f"
# Settings that are only tried in this shot: TRY="r.SSS.Scale 0;r.SSS.HalfRes 0". The log shows what they were set to.
IFS=';' read -ra tries <<<"${TRY:-}"
for try in "${tries[@]}"; do commands+=",5:$try,6:${try%% *}"; done
kind=MovieFrame movie=(-DUMPMOVIE)
stills() { # <picture>...
  commands+=",3:r.MotionBlurQuality 0,3:r.Tonemapper.Sharpen 0.6"
  kind=ScreenShot movie=() frames=$#
  # Until shortly before the first one nobody looks, so those pictures are drawn coarsely.
  (( $1 > 40 )) && commands+=",3:r.ScreenPercentage 25,$(( $1 - 16 )):r.ScreenPercentage 100"
  local at; for at in "$@"; do commands+=",$at:shot${INTERFACE- showui}"; done
}
scene() { # <level whose ending is replaced> <pictures> [stage file]
  frames=$(( $2 * RATE / 24 )); game=(-MenuCapture=Endings "-EndingOnly=$1" "-StageFile=$HERE/${3:-trailer-shots.txt}")
}
portrait() { # a scene with bare skin
  scene "$@"; (( post > 2 )) && post=2
  # On a processor the engine's fine pass for light inside skin leaves glowing green and magenta
  # specks. The simpler one does not, and looks the same.
  commands+=",3:r.SSS.Burley.Quality 0,3:r.SSS.Filter 0"
  extra+=(-notexturestreaming)  # the skin is sharp from the first picture
}
battle() { frames="$1"; game=(-NoFrontEnd -ArtTarget=Battle); }
case "$SHOT" in
  squad) scene 1 134 ;;
  survivor) portrait 2 153 ;;
  manticore) scene 3 98 ;;
  doors) scene 4 113 ;;
  hall) scene 5 101 ;;
  shelter) portrait 6 97 ;;
  face) portrait 1 110 shots-a.txt ;;
  converted) portrait 2 162 shots-a.txt ;;
  sael) portrait 3 157 shots-a.txt ;;
  plead) portrait 4 157 shots-a.txt ;;
  terminal) portrait 5 190 shots-a.txt ;;
  other) portrait 6 166 shots-a.txt ;;
  other2) portrait 6 166 shots-c.txt ;;
  people) portrait 1 162 shots-b.txt ;;
  remembers) portrait 2 162 shots-b.txt ;;
  maya) portrait 5 125 shots-b.txt ;;
  eye) portrait 6 75 shots-b.txt ;;
  t[0-9]-*) # the thriller: t1-Line is the scene Line of t1.txt
    number=0 pictures=0
    case "${SHOT#*-}" in
      Line) number=1 pictures=162 ;; Survivor) number=2 pictures=162 ;; Manticore) number=3 pictures=157 ;;
      Doors) number=4 pictures=157 ;; Failsafe) number=5 pictures=190 ;; Shelter) number=6 pictures=166 ;;
      *) echo "ERROR: no scene is called '${SHOT#*-}'." >&2; exit 2 ;;
    esac
    portrait "$number" "$pictures" "${SHOT%%-*}.txt"
    # Light that bounces needs seconds to spread after a cut, and would slowly fill these dark scenes.
    # Reflections taken from the picture itself leave glowing lines along its edges on a processor.
    commands+=",3:r.Lumen.DiffuseIndirect.Allow 0,3:r.DynamicGlobalIlluminationMethod 0,3:r.Lumen.Reflections.Allow 0,3:r.ReflectionMethod 0"
    # Beams in the haze are drawn in a coarse grid of the air; this one is finer.
    [[ -n "${PREVIEW:-}" ]] || commands+=",3:r.VolumetricFog.GridPixelSize 5,3:r.VolumetricFog.GridSizeZ 128" ;;
  fire)
    battle 178
    commands+=",$fight,38:slomo 1,39:BugItGo 1050 0 68 -5 0 0,40:Walk"
    shoot 7 74 92 108 124 140 156 172 ;;
  veil)
    battle 105
    commands+=",$fight,34:slomo 1,35:BugItGo 1900 -120 68 -3 3 0,36:Walk,40:Input.+key RightMouseButton"
    shoot 6 62 78 94 ;;
  charge) # as veil, but nobody shoots at the end and the creature arrives
    battle 142
    commands+=",$fight,34:slomo 1,35:BugItGo 1900 -120 68 -3 3 0,36:Walk"
    shoot 6 62 78 94 ;;
  squadfight) # beside the soldiers; needs a game with the enemies that attack beside them
    battle 190
    commands+=",3:SetGodMode 1,3:SetInfiniteAmmo 1,8:slomo 4,44:slomo 1,45:BugItGo 5020 -90 68 -1 178 0,46:Walk"
    shoot 7 84 104 122 140 158 176 ;;
  display) # the creature jumps at the player
    battle 0
    commands+=",$fight,34:slomo 1,35:BugItGo 1900 -120 68 -3 3 0,36:Walk"
    shoot 6 62 78 94 105 112
    stills 98 106 108 110 113 116 ;;
  display2) # the same without the girder beside them
    battle 0
    commands+=",$fight,34:slomo 1,35:BugItGo 2320 -110 68 -3 2 0,36:Walk"
    shoot 6 62 76 86 96 106 116
    stills 78 87 92 97 102 107 112 117 ;;
  map)
    # The key does nothing until the game has surveyed the level, which takes it about a hundred pictures.
    frames=0; game=(-NoFrontEnd -EndScenes)
    commands+=",240:Input.+key M,242:Input.-key M"
    stills 236 270 ;;
  *) echo "ERROR: no shot is called '$SHOT'." >&2; exit 2 ;;
esac

# Single pictures of a scene for the README: PHOTOS="60 90", without titles and bars.
# shellcheck disable=SC2086 # several numbers
[[ -z "${PHOTOS:-}" ]] || INTERFACE="" stills $PHOTOS

settings="sg.ResolutionQuality=100"
for group in ViewDistance AntiAliasing Shadow GlobalIllumination Reflection PostProcess Texture Effects Foliage Shading; do
  settings+=",sg.${group}Quality=$([[ "$group" == PostProcess ]] && echo "$post" || echo "$QUALITY")"
done
# One picture takes seconds on a processor. The engine assumes a hang after one minute.
settings+=",r.Streaming.PoolSize=1000,g.TimeoutForBlockOnRenderFence=1200000"
driver="$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' 2>/dev/null | head -1)"
[[ -n "$driver" ]] || { echo "ERROR: install mesa-vulkan-drivers for software rendering." >&2; exit 2; }
export VK_DRIVER_FILES="$driver" VK_ICD_FILENAMES="$driver"

chmod +x "$GAME/AshesOfHeaven/Binaries/Linux/AshesOfHeaven"
"$GAME/AshesOfHeaven/Binaries/Linux/AshesOfHeaven" AshesOfHeaven -vulkan -sm5 -AllowCPUDevices -RenderOffscreen -ForceRes \
  -unattended -nosound -nosplash "-ResX=$WIDTH" "-ResY=$HEIGHT" "-dpcvars=$settings" -saveddirsuffix=film -benchmark "-fps=$RATE" \
  "${movie[@]}" -csvCaptureFrames=100000 "-csvExecCmds=$commands" -stdout -FullStdOutLogOutput "${game[@]}" "${extra[@]}" >"$OUT/$SHOT.log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT

pictures="$GAME/AshesOfHeaven/Saved_film"
# The folder is not there until the first picture is.
count() { { find "$pictures" -name "$kind[0-9]*.png" 2>/dev/null || true; } | wc -l; }
last=-1
while kill -0 "$pid" 2>/dev/null; do
  now="$(count)"
  (( now / 10 > last / 10 || last < 0 )) && echo "$(date +%T) $now of $frames pictures"
  last="$now"
  # One more than needed, because the newest may still be half written.
  (( now > frames )) && break
  [[ "$kind" == ScreenShot ]] && (( now == frames )) && { sleep 20; break; }
  sleep "${PAUSE:-5}"
done
kill "$pid" 2>/dev/null || true
wait "$pid" 2>/dev/null || true

if (( $(count) < frames )); then
  echo "ERROR: the game stopped after $(count) of $frames pictures." >&2
  tail -n 30 "$OUT/$SHOT.log" >&2
  exit 1
fi
folder="$(dirname "$(find "$pictures" -name "$kind[0-9]*.png" | head -1)")"
sample=MovieFrame00012.png; [[ "$kind" == MovieFrame ]] || sample=ScreenShot00000.png
size="$(ffprobe -v error -show_entries stream=width,height -of csv=p=0 "$folder/$sample")"
[[ "$size" == "$WIDTH,$HEIGHT" ]] || { echo "ERROR: the pictures are $size instead of $WIDTH,$HEIGHT." >&2; exit 1; }
if [[ "$kind" == ScreenShot ]]; then
  ffmpeg -v error -y -start_number 0 -i "$folder/ScreenShot%05d.png" -vf "scale=$(( WIDTH * 2 / 3 )):$(( HEIGHT * 2 / 3 )):flags=lanczos,format=rgb24" -start_number 0 "$OUT/$SHOT-%d.png"
  ls -l "$OUT"
  exit 0
fi
# The first pictures are smaller, from before the game changed its size; the scaler takes them too.
ffmpeg -v error -y -framerate "$RATE" -start_number 0 -i "$folder/MovieFrame%05d.png" -frames:v "$frames" \
  -vf "scale=1920:1080:flags=lanczos,format=yuv444p" -c:v libx264 -preset medium -crf 6 "$OUT/$SHOT.mkv"
ls -l "$OUT"
