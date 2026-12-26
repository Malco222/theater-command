#!/bin/bash
# The film's view under the water, checked without Unreal: every recorded convoy night played through it (attack_test.cpp), and,
# where a dxc is given (DXC=/path/to/dxc), the ink compiled as the Mac's shader compiler takes it (chip_check.py).
#   Tools/sea_under/run.sh            all of it, about a minute on four cores
# Pictures and films: look.cpp (its own words at its top).
set -e
cd "$(dirname "$0")/../.."
S=Source/TheaterCommand
OUT="${SEA_UNDER_OUT:-$(mktemp -d)}"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$S"
CORES="$(nproc 2>/dev/null || sysctl -n hw.ncpu)"
CORE="Battle/SeaUnderCore Battle/SeaUnderTale Battle/SeaUnderFilm Battle/SeaUnderLive Battle/ConvoyLooksCore Battle/SeaShow Battle/ShipGuns Battle/SeaFeed Battle/AirFeed Battle/AirShow Battle/AirShowTroops Battle/AirMarks Battle/AirSky Effects/TheaterFxCore"
for F in $CORE; do echo "$S/$F.cpp $OUT/$(basename "$F").o"; done | xargs -P "$CORES" -L 1 sh -c "g++ $FLAGS -c \$0 -o \$1"
g++ $FLAGS Tools/sea_under/attack_test.cpp "$OUT"/*.o -o "$OUT/attack_test"
# (two-lines-guns is a surface battle: nothing under the water in it)
ls Tools/sea_show/recordings/convoy*.json Tools/sea_show/stand-ins/*.json | xargs -P "$CORES" -L 1 "$OUT/attack_test"
if [ -n "$DXC" ]; then python3 Tools/sea_under/chip_check.py "$DXC"; else echo "(the ink's own check left out: no DXC given)"; fi
