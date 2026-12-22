#!/bin/bash
# The live ground battle's cloud test (release 2): the rules fight a battle live (src/battle/land/live.ts, as the 3D game
# will ask for it), deltas.ts writes what the game hears, and the game's own LandFeed grows the battle from it
# (land_live_test.cpp). Usage: Tools/land_live/run.sh [key] [seed] [me] [seconds a tick]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
"$REPO/node_modules/.bin/esbuild" "$HERE/deltas.ts" --bundle --platform=node --format=esm --outfile="$OUT/land-live-deltas.mjs" --log-level=warning
CORES="$SRC/Battle/LandJson.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandPlay.cpp $SRC/Battle/LandDesk.cpp"
CXX="${CXX:-g++}"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/land_live_test.cpp" $CORES -o "$OUT/land_live_test"
if command -v clang++ >/dev/null 2>&1; then
  clang++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/land_live_test.cpp" $CORES -o "$OUT/land_live_test_clang"
fi
STATUS=0
# (land fix 15 Dec, TESTS-5: the battles are fought with the stretcher bearers off, as the game ships them (the
# bearers row is off for its get-up fault: a light case who rises in the rules is never stood up again on the screen),
# so this test, men.sh and kit.sh test what he plays. LAND_LIVE_BEARERS=1 fights them with the bearers, as before. A
# folder fought the other way is fought again.)
export LAND_LIVE_BEARERS="${LAND_LIVE_BEARERS:-0}"
run() {
  local WANT="bearers=$LAND_LIVE_BEARERS switches=${LAND_LIVE_SWITCHES:-}"
  if [ ! -f "$OUT/$1/deltas.jsonl" ] || [ -n "${LAND_LIVE_FIGHT:-}" ] || [ "$(cat "$OUT/$1/fought-with" 2>/dev/null)" != "$WANT" ]; then
    node "$OUT/land-live-deltas.mjs" "$OUT/$1" "${@:2}"
    echo "$WANT" > "$OUT/$1/fought-with"
  fi
  "$OUT/land_live_test" "$OUT/$1" || STATUS=1
}
if [ "$#" -gt 0 ]; then run one "$@"; else
  run normandy normandy-1944 11 att 0.5 orders
  run normandy-film normandy-1944 11 none 1.7
  # (he defends: the after card's level is the defence's own, SCREEN-1)
  run normandy-def normandy-1944 11 def 1.7
fi
exit $STATUS
