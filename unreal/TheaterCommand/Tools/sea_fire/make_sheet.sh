#!/bin/bash
# Makes T_SeaFire.png again, the sheet of flames and smoke that M_SeaFire shows (Tools/build_content.py): the burning oil
# (oil_fire.cpp) and the rolling smoke (billow.cpp) are simulated, then sheet.py takes their pictures. About five minutes
# on four cores; the game needs it only when the look of its sea fires is to change.
#
#     Tools/sea_fire/make_sheet.sh [out.png] [work folder]     (default T_SeaFire.png here, ${TMPDIR:-/tmp}/sea_fire_sheet)
#
# Flames are chaos: another compiler or machine gives another fire of the same kind, not the same picture. Look at a new
# sheet before it takes the old one's place. Needs g++ with OpenMP, and Python with numpy and Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SHEET="${1:-$HERE/T_SeaFire.png}"
WORK="${2:-${TMPDIR:-/tmp}/sea_fire_sheet}"
rm -rf "$WORK/fire"
mkdir -p "$WORK/fire"
for TOOL in oil_fire billow; do
  g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/$TOOL.cpp" -o "$WORK/$TOOL"
done
"$WORK/billow" "$WORK/smoke.raw" 192 80 0.06 11
# (12 metres of sea, 5.25 deep and 15 high; 120 frames to catch, then 82 kept, 60 a second)
"$WORK/oil_fire" "$WORK/fire" 192 84 240 120 82 5 12 0 0.025 13
python3 "$HERE/sheet.py" "$WORK/fire" "$WORK/smoke.raw" 192 "$SHEET"
