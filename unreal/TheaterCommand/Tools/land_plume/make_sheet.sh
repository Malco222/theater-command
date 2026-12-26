#!/bin/bash
# Makes T_LandPlume.png again, the sheet of a burning dump's smoke that M_LandVeil shows on a land battle's skyline
# (Tools/build_content.py): the smoke is simulated and filmed (plume.cpp), then sheet.py packs its pictures and lets the
# film's end run into its beginning. Some twenty-five minutes on four cores; the game needs it only when the look of its smoke
# columns is to change.
#
#     Tools/land_plume/make_sheet.sh [out.png] [work folder]     (default T_LandPlume.png here, ${TMPDIR:-/tmp}/land_plume_sheet)
#
# Needs g++ with OpenMP, and Python with numpy and Pillow. "-DPLUME_CELLS=72" makes a quick rough one (the air's cells twice
# as wide).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SHEET="${1:-$HERE/T_LandPlume.png}"
WORK="${2:-${TMPDIR:-/tmp}/land_plume_sheet}"
mkdir -p "$WORK"
g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/plume.cpp" -o "$WORK/plume"
"$WORK/plume" "$WORK/plume.raw" 256 1
python3 "$HERE/sheet.py" 256 "$SHEET" "$WORK/plume.raw"
