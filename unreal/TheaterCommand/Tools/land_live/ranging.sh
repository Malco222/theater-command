#!/bin/bash
# Sound ranging's cloud test (release 2, off on the ship list): the Normandy battle fought with the rule on, once with him
# attacking and once defending, then read and played as the 3D game does (ranging_test.cpp).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}/ranging"
mkdir -p "$OUT"
"$REPO/node_modules/.bin/esbuild" "$HERE/deltas.ts" --bundle --platform=node --format=esm --outfile="$OUT/deltas.mjs" --log-level=warning
CORES="$SRC/Battle/LandJson.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandPlay.cpp $SRC/Battle/LandCommand.cpp"
CXX="${CXX:-g++}"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/ranging_test.cpp" $CORES -o "$OUT/ranging_test"
if command -v clang++ >/dev/null 2>&1; then
  clang++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/ranging_test.cpp" $CORES -o "$OUT/ranging_test_clang"
fi
export LAND_LIVE_SWITCHES="${LAND_LIVE_SWITCHES:-soundranging}"
export LAND_LIVE_BEARERS="${LAND_LIVE_BEARERS:-0}"
node "$OUT/deltas.mjs" "$OUT/att" normandy-1944 3 att 0.5 answer &
ATT=$!
node "$OUT/deltas.mjs" "$OUT/def" normandy-1944 3 def 0.5 &
DEF=$!
wait "$ATT"
wait "$DEF"
"$OUT/ranging_test" "$OUT/att" "$OUT/def"
