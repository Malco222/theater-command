#!/bin/bash
# Makes T_ShipDebris.png again, the sheet of what a blast throws off a ship that M_SeaFilm shows (Tools/build_content.py):
# the burst and four great pieces turning over are simulated and filmed (debris.cpp), then sheet.py packs their pictures.
# Half a minute on four cores; the game needs it only when the look of its debris is to change.
#
#     Tools/ship_debris/make_sheet.sh [out.png] [work folder]     (default T_ShipDebris.png here, ${TMPDIR:-/tmp}/ship_debris_sheet)
#
# Needs g++ with OpenMP, and Python with numpy and Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SHEET="${1:-$HERE/T_ShipDebris.png}"
WORK="${2:-${TMPDIR:-/tmp}/ship_debris_sheet}"
mkdir -p "$WORK"
g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/debris.cpp" -o "$WORK/debris"
# (the burst by the dice of the last number: arcs to every side, and not alike)
"$WORK/debris" burst "$WORK/burst.raw" 512 56 5
for K in 0 1 2 3; do
	"$WORK/debris" piece "$WORK/piece$K.raw" 128 32 "$K"
done
python3 "$HERE/sheet.py" "$SHEET" "$WORK/burst.raw" "$WORK"/piece{0,1,2,3}.raw
