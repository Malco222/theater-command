#!/bin/bash
# The small map of the sky's cloud test (release 2, row flySkyZoom): builds Battle/AirSkyMap (the game's own code, no
# engine) and holds that it draws closer to a fight, keeps what matters on it, never leaves the board and moves evenly
# (air_sky_map_test.cpp says each). No battle is flown: seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}"
mkdir -p "$OUT"
FILES=("$HERE/air_sky_map_test.cpp" "$SRC/Battle/AirSkyMap.cpp")
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/air_sky_map_test"
"$OUT/air_sky_map_test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/air_sky_map_test_clang"
  "$OUT/air_sky_map_test_clang" > /dev/null
fi
