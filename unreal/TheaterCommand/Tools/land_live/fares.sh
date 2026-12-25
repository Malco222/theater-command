#!/bin/bash
# How each of the player's fights is going (release 2, row fares): builds Battle/LandFares (the game's own code, no engine)
# and holds it by hand (land_fares_test.cpp says what), then, over practice battles fought here by the rules as they ship
# (fares-battles.ts), whether WINNING and LOSING come true. Usage: fares.sh [seeds, ten battles each; 6; 0 the by-hand part
# alone]. About half a minute.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
SEEDS="${1:-6}"
mkdir -p "$OUT"
FILES=("$HERE/land_fares_test.cpp" "$SRC/Battle/LandFares.cpp" "$SRC/Battle/LandMoments.cpp" "$SRC/Battle/LandFeed.cpp" "$SRC/Battle/LandJson.cpp")
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/land_fares_test" & GCC=$!
BATTLES=()
JOBS=()
if [ "$SEEDS" -gt 0 ]; then
  "$REPO/node_modules/.bin/esbuild" "$HERE/fares-battles.ts" --bundle --platform=node --format=esm --outfile="$OUT/fares-battles.mjs" --log-level=warning
  for P in 0 1 2; do
    THEATER_REPO="$REPO" node "$OUT/fares-battles.mjs" "$OUT/fares-$P.txt" 1 "$SEEDS" "$P" 3 & JOBS+=($!)
    BATTLES+=("$OUT/fares-$P.txt")
  done
fi
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/land_fares_test_clang"
fi
wait $GCC
for J in ${JOBS[@]+"${JOBS[@]}"}; do wait "$J"; done
if [ -x "$OUT/land_fares_test_clang" ]; then "$OUT/land_fares_test_clang" > /dev/null; fi
"$OUT/land_fares_test" ${BATTLES[@]+"${BATTLES[@]}"}
