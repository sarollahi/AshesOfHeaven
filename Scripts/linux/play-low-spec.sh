#!/usr/bin/env bash
set -euo pipefail

# Starts the packaged game with everything turned down, for old or integrated graphics.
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
fi

low="sg.ViewDistanceQuality=0,sg.AntiAliasingQuality=0,sg.ShadowQuality=0"
low+=",sg.GlobalIlluminationQuality=0,sg.ReflectionQuality=0,sg.PostProcessQuality=0"
low+=",sg.TextureQuality=0,sg.EffectsQuality=0,sg.FoliageQuality=0,sg.ShadingQuality=0"

exec ./AshesOfHeaven.sh -vulkan -sm5 -windowed \
  "-ResX=${AH_WIDTH:-960}" "-ResY=${AH_HEIGHT:-540}" "-dpcvars=$low" -log "${extra[@]}" "$@"
