#!/bin/bash
# Makes T_LandFire.png and T_AirFire.png again, the sheets of the land and air battles' filmed fires that M_LandFire and
# M_AirFire show (Tools/build_content.py): battle_fire.cpp simulates a burning vehicle's fire and an aircraft's in its
# slipstream, sheet.py lights them and lays them out. About six minutes on four cores; the game needs it only when the look
# of those fires is to change.
#
#     Tools/battle_fire/make_sheets.sh [folder for the sheets] [work folder]     (default here, ${TMPDIR:-/tmp}/battle_fire_sheets)
#
# Flames are chaos: another compiler or machine gives another fire of the same kind, not the same picture. Look at a new
# sheet before it takes the old one's place. Needs g++ with OpenMP, and Python with numpy and Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SHEETS="${1:-$HERE}"
WORK="${2:-${TMPDIR:-/tmp}/battle_fire_sheets}"
rm -rf "$WORK/wreck" "$WORK/slip"
mkdir -p "$WORK/wreck" "$WORK/slip"
g++ -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Werror "$HERE/battle_fire.cpp" -o "$WORK/battle_fire"
"$WORK/battle_fire" wreck "$WORK/wreck" 128 128 256 80 72 5
"$WORK/battle_fire" slip "$WORK/slip" 96 96 384 45 72 3
python3 "$HERE/sheet.py" wreck "$WORK/wreck" 6.5 "$SHEETS/T_LandFire.png"
python3 "$HERE/sheet.py" slip "$WORK/slip" 4.4 "$SHEETS/T_AirFire.png"
