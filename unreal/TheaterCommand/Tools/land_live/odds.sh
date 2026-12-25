#!/bin/bash
# The words by his pointer for what an attack would cost (release 2, row odds): builds Battle/LandOdds (the game's own
# code, no engine) and holds what it reads, says and asks (land_odds_test.cpp). Seconds. The rules' part, whether the
# words come true, is tests/land-outlook.test.ts.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
FILES=("$HERE/land_odds_test.cpp" "$SRC/Battle/LandOdds.cpp")
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/land_odds_test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/land_odds_test_clang"
  "$OUT/land_odds_test_clang" > /dev/null || { echo "FAIL (the clang build)"; "$OUT/land_odds_test_clang" || true; exit 1; }
fi
"$OUT/land_odds_test"
