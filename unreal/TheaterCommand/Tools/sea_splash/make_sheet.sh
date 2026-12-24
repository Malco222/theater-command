#!/bin/bash
# Makes T_SeaSplash.png again, the sheet of the sea battle's columns of water that M_SeaFilm shows (Tools/build_content.py):
# two big shells' columns are simulated and filmed (splash.cpp), then sheet.py packs their pictures. About two minutes on
# four cores; the game needs it only when the look of its splashes is to change.
#
#     Tools/sea_splash/make_sheet.sh [out.png] [work folder]     (default T_SeaSplash.png here, ${TMPDIR:-/tmp}/sea_splash_sheet)
#
# Needs g++ with OpenMP, and Python with numpy and Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SHEET="${1:-$HERE/T_SeaSplash.png}"
WORK="${2:-${TMPDIR:-/tmp}/sea_splash_sheet}"
mkdir -p "$WORK"
g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/splash.cpp" -o "$WORK/splash"
# (two columns of 64 pictures, each picture 256 by 512, by the dice of the last number: ragged heads, and not alike)
"$WORK/splash" "$WORK/one.raw" 256 64 2
"$WORK/splash" "$WORK/two.raw" 256 64 9
python3 "$HERE/sheet.py" 256 "$SHEET" "$WORK/one.raw" "$WORK/two.raw"
