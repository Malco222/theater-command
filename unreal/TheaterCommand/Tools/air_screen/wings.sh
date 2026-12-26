#!/bin/bash
# The cloud test of the one card for a whole air formation (release 2, row flyWingCards): builds Battle/AirWings (the game's
# own code, no engine) and holds which squadrons share a card, how a card counts and what it says (air_wings_test.cpp says
# each). No battle is flown: seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}"
mkdir -p "$OUT"
FILES=("$HERE/air_wings_test.cpp" "$SRC/Battle/AirWings.cpp")
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/air_wings_test"
# (clang where it is here, with the Mac's -Wunreachable-code-aggressive)
if command -v clang++ >/dev/null 2>&1; then clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/air_wings_test"; fi
"$OUT/air_wings_test"
