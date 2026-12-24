#!/bin/bash
# Fighting on after the break (release 2, the row "pursue"): the rules' doorway asked as the 3D game asks it, and the
# battles it gives read by the game's own reader (pursue-deltas.ts, land_live_pursue_test.cpp).
# Usage: Tools/land_live/pursue.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}/pursue"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
CORES="$SRC/Battle/LandJson.cpp $SRC/Battle/LandFeed.cpp"
"${CXX:-g++}" $FLAGS "$HERE/land_live_pursue_test.cpp" $CORES -o "$OUT/land_live_pursue_test"
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "$HERE/land_live_pursue_test.cpp" $CORES -o "$OUT/land_live_pursue_test_clang"
fi
"$REPO/node_modules/.bin/esbuild" "$HERE/pursue-deltas.ts" --bundle --platform=node --format=esm --outfile="$OUT/land-live-pursue.mjs" --log-level=warning
STATUS=0
node "$OUT/land-live-pursue.mjs" "$OUT" || STATUS=1
"$OUT/land_live_pursue_test" "$OUT" || STATUS=1
exit $STATUS
