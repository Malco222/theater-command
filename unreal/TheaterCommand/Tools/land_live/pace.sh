#!/bin/bash
# The live ground battle's rules thread asked for a piece only when a step is due (Battle/LandLivePace.h), and the battle
# fought that way the very battle it was (pace-check.ts, on the real rules). Usage: Tools/land_live/pace.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
STATUS=0
"${CXX:-g++}" $FLAGS "$HERE/land_live_pace_test.cpp" -o "$OUT/land_live_pace_test"
"$OUT/land_live_pace_test" || STATUS=1
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "$HERE/land_live_pace_test.cpp" -o "$OUT/land_live_pace_test_clang"
fi
"$REPO/node_modules/.bin/esbuild" "$HERE/pace-check.ts" --bundle --platform=node --format=esm --outfile="$OUT/land-live-pace.mjs" --log-level=warning
node "$OUT/land-live-pace.mjs" || STATUS=1
exit $STATUS
