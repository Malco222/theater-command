#!/bin/bash
# Makes T_SeaSplash.png and T_SeaFling.png again, the sheets of the sea battle's columns of water and of what a hit flings out
# round them, which M_SeaFilm shows (Tools/build_content.py): two big shells' hits are simulated and filmed (splash.cpp), then
# sheet.py packs their pictures. About a minute for the fling, four for the column on four cores; the game needs it only when the look of its splashes is to
# change.
#
#     Tools/sea_splash/make_sheet.sh [column|fling|both] [out folder] [work folder]     (default both, here, ${TMPDIR:-/tmp}/sea_splash_sheet)
#
# Needs g++ with OpenMP, and Python with numpy and Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
WHICH="${1:-both}"
TO="${2:-$HERE}"
WORK="${3:-${TMPDIR:-/tmp}/sea_splash_sheet}"
case "$WHICH" in column|fling|both) ;; *) echo "make_sheet.sh: column, fling or both, not $WHICH" >&2; exit 2 ;; esac
mkdir -p "$WORK"
g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/splash.cpp" -o "$WORK/splash"
# (each by the dice of its last number: ragged heads, and not alike)
if [ "$WHICH" != fling ]; then
  # (two columns of 64 pictures, each picture 256 by 512)
  "$WORK/splash" "$WORK/one.raw" 256 64 2 column
  "$WORK/splash" "$WORK/two.raw" 256 64 9 column
  python3 "$HERE/sheet.py" column 256 "$TO/T_SeaSplash.png" "$WORK/one.raw" "$WORK/two.raw"
fi
if [ "$WHICH" != column ]; then
  # (two of 32 pictures, each picture 512 by 256)
  "$WORK/splash" "$WORK/one.raw" 512 32 3 fling
  "$WORK/splash" "$WORK/two.raw" 512 32 8 fling
  python3 "$HERE/sheet.py" fling 512 "$TO/T_SeaFling.png" "$WORK/one.raw" "$WORK/two.raw"
fi
