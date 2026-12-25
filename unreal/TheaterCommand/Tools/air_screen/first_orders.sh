#!/bin/bash
# The cloud test of the orders before the formations meet (release 2, row flyFirstOrders): builds Battle/AirFirstOrders
# (the game's own code, no engine) and holds when a climb is called in time, when too late, and how long the sky waits
# (air_first_orders_test.cpp says each), and that with the game's own clock and its black (Battle/AirDesk) the picture
# stays clear while it does. No battle is flown: under a minute, most of it the build.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}"
mkdir -p "$OUT"
FILES=("$HERE/air_first_orders_test.cpp")
for C in AirFirstOrders AirDesk AirHudWords AirShow AirShowTroops AirMarks ShipGuns AirSky AirFeed AirGround; do FILES+=("$SRC/Battle/$C.cpp"); done
FILES+=("$SRC/Effects/TheaterFxCore.cpp")
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
# (clang where it is here, with the Mac's -Wunreachable-code-aggressive)
if command -v clang++ >/dev/null 2>&1; then CXX=clang++; FLAGS="$FLAGS -Wunreachable-code-aggressive"; fi
mkdir -p "$OUT/first"
export CXX="${CXX:-g++}" FLAGS OUT
printf '%s\n' "${FILES[@]}" | xargs -P 4 -I{} bash -c '$CXX $FLAGS -c "{}" -o "$OUT/first/$(basename "{}" .cpp).o"'
"$CXX" "$OUT"/first/*.o -o "$OUT/air_first_orders_test"
"$OUT/air_first_orders_test"
