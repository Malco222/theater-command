#!/bin/bash
# The cloud test of the line NEXT TIME on the card of an air battle that went badly (release 2, part of the row
# flyOrderWords): builds Battle/AirNextTime (the game's own code, no engine) and holds each lesson, where it is drawn and
# where not (air_next_time_test.cpp says each); then that the scene enters every order and every dive. Seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
# (clang where it is here, with the Mac's -Wunreachable-code-aggressive)
if command -v clang++ >/dev/null 2>&1; then CXX=clang++; FLAGS="$FLAGS -Wunreachable-code-aggressive"; fi
"${CXX:-g++}" $FLAGS "$HERE/air_next_time_test.cpp" "$SRC/Battle/AirNextTime.cpp" "$SRC/Battle/AirHudWords.cpp" -o "$OUT/air_next_time_test"
"$OUT/air_next_time_test"
"$OUT/air_next_time_test" --source "$SRC/Battle"
