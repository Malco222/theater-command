#!/bin/bash
# The cloud test of the key that takes all his fighters (release 2, row flyAllFighters): builds Battle/AirHand (the game's
# own code, no engine) and holds whom it takes, what a second press takes and what is said (air_all_fighters_test.cpp says
# each). No battle is flown: seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}"
mkdir -p "$OUT"
FILES=("$HERE/air_all_fighters_test.cpp" "$SRC/Battle/AirHand.cpp")
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/air_all_fighters_test"
# (clang where it is here, with the Mac's -Wunreachable-code-aggressive)
if command -v clang++ >/dev/null 2>&1; then clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/air_all_fighters_test"; fi
"$OUT/air_all_fighters_test"
