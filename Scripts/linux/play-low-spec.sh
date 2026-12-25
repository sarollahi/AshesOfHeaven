#!/usr/bin/env bash
set -euo pipefail

# Starts the packaged game with everything turned down, for old or integrated graphics.
#
#   AH_QUALITY=2 ./play-low-spec.sh            0 is the lowest and the default, 3 is full quality.
#   AH_WIDTH=1280 AH_HEIGHT=720 ./play-low-spec.sh
#
# Extra arguments go to the game, for example: ./play-low-spec.sh -NoFrontEnd
#
#   AH_SOFTWARE_VULKAN=1 ./play-low-spec.sh    draw on the processor instead. Far too slow to
#                                              play, but shows whether the graphics driver is
#                                              what stops the game from starting.

cd "$(dirname "${BASH_SOURCE[0]}")"

extra=()
if [[ "${AH_SOFTWARE_VULKAN:-0}" == "1" ]]; then
  driver="$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' 2>/dev/null | head -1)"
  [[ -n "$driver" ]] || { echo "ERROR: install mesa-vulkan-drivers for software rendering." >&2; exit 2; }
  export VK_DRIVER_FILES="$driver" VK_ICD_FILENAMES="$driver"
  extra+=(-AllowCPUDevices)
  # One frame can take minutes on a processor. The engine assumes a hang after one.
  slow=",g.TimeoutForBlockOnRenderFence=1200000"
fi

quality="${AH_QUALITY:-0}"
[[ "$quality" =~ ^[0-3]$ ]] || { echo "ERROR: AH_QUALITY must be 0, 1, 2 or 3." >&2; exit 2; }
settings="sg.ResolutionQuality=$((60 + quality * 13))"
for group in ViewDistance AntiAliasing Shadow GlobalIllumination Reflection PostProcess Texture Effects Foliage Shading; do
  settings+=",sg.${group}Quality=$quality"
done
if (( quality < 2 )); then
  # The cheaper of the two temporal filters. Without either, every edge crawls.
  settings+=",r.AntiAliasingMethod=2"
fi

exec ./AshesOfHeaven.sh -vulkan -sm5 -windowed \
  "-ResX=${AH_WIDTH:-960}" "-ResY=${AH_HEIGHT:-540}" "-dpcvars=$settings${slow:-}" -log "${extra[@]}" "$@"
