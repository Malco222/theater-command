#!/bin/bash
# Makes T_SeaFire.png again, the sheet of flames and smoke that M_SeaFire shows (Tools/build_content.py): the burning oil
# with the smoke it turns into (oil_fire.cpp) and a piece of the column that smoke climbs in (plume.cpp) are simulated,
# then sheet.py takes their pictures. About thirteen minutes on four cores; the game needs it only when the look of its sea
# fires is to change.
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
for TOOL in oil_fire plume; do
  g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/$TOOL.cpp" -o "$WORK/$TOOL"
done
# (two sides of it, 64 pictures of each, a tenth of a second apart)
"$WORK/plume" "$WORK/smoke.raw" 192 256 64 0.1 3 0.28 20 0.6
# (34 metres of sea, as sheet.py's METRES has it, 14 deep and 64 high; 420 frames for it to catch and its smoke to climb,
# then 72 kept, 30 a second)
"$WORK/oil_fire" "$WORK/fire" 256 106 480 420 72 9 34 0 0.02 20 1.45 1.1 1.8
python3 "$HERE/sheet.py" "$WORK/fire" "$WORK/smoke.raw" 256 "$SHEET"
