#!/bin/bash
# Makes T_LandShot.png again, the sheet of a big gun's smoke that M_LandFilm shows (Tools/build_content.py): a gun without a
# muzzle brake and one with it are fired and filmed (shot.cpp), then sheet.py packs their pictures. Some ten minutes on four
# cores; the game needs it only when the look of its guns' smoke is to change.
#
#     Tools/land_muzzle/make_sheet.sh [out.png] [work folder]     (default T_LandShot.png here, ${TMPDIR:-/tmp}/land_shot_sheet)
#
# Needs g++ with OpenMP, and Python with numpy and Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SHEET="${1:-$HERE/T_LandShot.png}"
WORK="${2:-${TMPDIR:-/tmp}/land_shot_sheet}"
mkdir -p "$WORK"
g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/shot.cpp" -o "$WORK/shot"
"$WORK/shot" "$WORK/plain.raw" 512 3 1 brake=0
"$WORK/shot" "$WORK/brake.raw" 512 3 1 brake=1
python3 "$HERE/sheet.py" 512 "$SHEET" "$WORK/plain.raw" "$WORK/brake.raw"
