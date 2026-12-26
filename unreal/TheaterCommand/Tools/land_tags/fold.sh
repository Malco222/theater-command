#!/bin/bash
# One name for a corps whose units' names would crowd the general's screen (release 2, the row "corpsnames"): builds
# Battle/LandFold (the game's own code, no engine) with its test and runs it. Usage: Tools/land_tags/fold.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_TAGS_OUT:-${TMPDIR:-/tmp}/land_tags}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
${CXX:-g++} $FLAGS "$HERE/land_fold_test.cpp" "$SRC/Battle/LandFold.cpp" -o "$OUT/land_fold_test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then clang++ $FLAGS -Wunreachable-code-aggressive "$HERE/land_fold_test.cpp" "$SRC/Battle/LandFold.cpp" -o "$OUT/land_fold_test_clang"; fi
"$OUT/land_fold_test"
