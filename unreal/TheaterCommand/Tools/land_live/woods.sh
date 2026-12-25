#!/bin/bash
# The line round the woods on the general's screen (release 2): builds Battle/LandWoodsLine (the game's own code, no
# engine) and holds what the screen says of it: every square of the rules lies on its right side; no stair of right
# angles is left; no more pieces than the squares' own edges had (land_woods_test.cpp says each). Seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
$CXX $FLAGS "$HERE/land_woods_test.cpp" "$SRC/Battle/LandWoodsLine.cpp" -o "$OUT/land_woods_test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "$HERE/land_woods_test.cpp" "$SRC/Battle/LandWoodsLine.cpp" -o "$OUT/land_woods_test_clang"
  "$OUT/land_woods_test_clang" > /dev/null || { echo "FAIL (the clang build)"; exit 1; }
fi
"$OUT/land_woods_test" "$@"
