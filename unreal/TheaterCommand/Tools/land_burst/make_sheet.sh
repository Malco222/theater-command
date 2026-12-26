#!/bin/bash
# Makes T_LandBurst.png again, the sheet of the land battle's shell bursts that M_LandFilm shows (Tools/build_content.py): two
# shells that burst in the ground are simulated and filmed (burst.cpp), then sheet.py packs their pictures. About a quarter of
# an hour on four cores; the game needs it only when the look of its bursts is to change.
#
#     Tools/land_burst/make_sheet.sh [out.png] [work folder]     (default T_LandBurst.png here, ${TMPDIR:-/tmp}/land_burst_sheet)
#
# Needs g++ with OpenMP, and Python with numpy and Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SHEET="${1:-$HERE/T_LandBurst.png}"
WORK="${2:-${TMPDIR:-/tmp}/land_burst_sheet}"
mkdir -p "$WORK"
g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/burst.cpp" -o "$WORK/burst"
# (two bursts of 64 pictures, each picture 256 by 256, by the dice of the last number: ragged crowns, and not alike)
"$WORK/burst" "$WORK/one.raw" 256 64 7
"$WORK/burst" "$WORK/two.raw" 256 64 11
python3 "$HERE/sheet.py" 256 "$SHEET" "$WORK/one.raw" "$WORK/two.raw"
