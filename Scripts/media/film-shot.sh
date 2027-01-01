#!/usr/bin/env bash
set -euo pipefail

# Films one shot of the README trailer with a packaged Development game, drawn on the processor.
# Usage: film-shot.sh <shot> <game folder> <output folder>
# The picture is drawn larger than Full HD and made smaller afterwards, which gives smooth edges.

SHOT="$1" GAME="$(cd "$2" && pwd)" HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$3"; OUT="$(cd "$3" && pwd)"
WIDTH="${WIDTH:-2560}" HEIGHT="${HEIGHT:-1440}"

# Everything happens by the number of the picture, so a shot is the same every time.
fight="3:SetGodMode 1,3:SetInfiniteAmmo 1,4:DestroyAll AHHumanSoldierCharacter,7:DestroyAll AHHumanSoldierCharacter,8:slomo 4"
shoot() { # <pictures the trigger is held> <picture>...
  local held="$1" at; shift
  for at in "$@"; do commands+=",$at:Input.+key LeftMouseButton,$((at + held)):Input.-key LeftMouseButton"; done
}
commands="1:r.Streaming.FullyLoadUsedTextures 1,1:r.Streaming.FramesForFullUpdate 1,2:r.SetRes ${WIDTH}x${HEIGHT}f"
scene() { frames="$2"; game=(-MenuCapture=Endings "-EndingOnly=$1" "-StageFile=$HERE/trailer-shots.txt"); }
battle() { frames="$1"; game=(-NoFrontEnd -ArtTarget=Battle); }
case "$SHOT" in
  squad) scene 1 134 ;;
  survivor) scene 2 153 ;;
  manticore) scene 3 98 ;;
  doors) scene 4 113 ;;
  hall) scene 5 101 ;;
  shelter) scene 6 97 ;;
  fire)
    battle 178
    commands+=",$fight,38:slomo 1,39:BugItGo 1050 0 68 -5 0 0,40:Walk"
    shoot 7 74 92 108 124 140 156 172 ;;
  veil)
    battle 105
    commands+=",$fight,34:slomo 1,35:BugItGo 1900 -120 68 -3 3 0,36:Walk,40:Input.+key RightMouseButton"
    shoot 6 62 78 94 ;;
  *) echo "ERROR: no shot is called '$SHOT'." >&2; exit 2 ;;
esac

settings="sg.ResolutionQuality=100"
for group in ViewDistance AntiAliasing Shadow GlobalIllumination Reflection PostProcess Texture Effects Foliage Shading; do
  settings+=",sg.${group}Quality=3"
done
# One picture takes seconds on a processor. The engine assumes a hang after one minute.
settings+=",r.Streaming.PoolSize=1000,g.TimeoutForBlockOnRenderFence=1200000"
driver="$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' 2>/dev/null | head -1)"
[[ -n "$driver" ]] || { echo "ERROR: install mesa-vulkan-drivers for software rendering." >&2; exit 2; }
export VK_DRIVER_FILES="$driver" VK_ICD_FILENAMES="$driver"

chmod +x "$GAME/AshesOfHeaven/Binaries/Linux/AshesOfHeaven"
"$GAME/AshesOfHeaven/Binaries/Linux/AshesOfHeaven" AshesOfHeaven -vulkan -sm5 -AllowCPUDevices -RenderOffscreen -ForceRes \
  -unattended -nosound -nosplash "-ResX=$WIDTH" "-ResY=$HEIGHT" "-dpcvars=$settings" -saveddirsuffix=film -benchmark -fps=24 \
  -DUMPMOVIE -csvCaptureFrames=100000 "-csvExecCmds=$commands" -stdout -FullStdOutLogOutput "${game[@]}" >"$OUT/$SHOT.log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT

pictures="$GAME/AshesOfHeaven/Saved_film"
# The folder is not there until the first picture is.
count() { { find "$pictures" -name 'MovieFrame[0-9]*.png' 2>/dev/null || true; } | wc -l; }
last=-1
while kill -0 "$pid" 2>/dev/null; do
  now="$(count)"
  (( now / 10 > last / 10 || last < 0 )) && echo "$(date +%T) $now of $frames pictures"
  last="$now"
  # One more than needed, because the newest may still be half written.
  (( now > frames )) && break
  sleep "${PAUSE:-5}"
done
kill "$pid" 2>/dev/null || true
wait "$pid" 2>/dev/null || true

if (( $(count) < frames )); then
  echo "ERROR: the game stopped after $(count) of $frames pictures." >&2
  tail -n 30 "$OUT/$SHOT.log" >&2
  exit 1
fi
folder="$(dirname "$(find "$pictures" -name 'MovieFrame[0-9]*.png' | head -1)")"
size="$(ffprobe -v error -show_entries stream=width,height -of csv=p=0 "$folder/MovieFrame00012.png")"
[[ "$size" == "$WIDTH,$HEIGHT" ]] || { echo "ERROR: the pictures are $size instead of $WIDTH,$HEIGHT." >&2; exit 1; }
# The first pictures are smaller, from before the game changed its size; the scaler takes them too.
ffmpeg -v error -y -framerate 24 -start_number 0 -i "$folder/MovieFrame%05d.png" -frames:v "$frames" \
  -vf "scale=1920:1080:flags=lanczos,format=yuv444p" -c:v libx264 -preset medium -crf 6 "$OUT/$SHOT.mkv"
ls -l "$OUT"
