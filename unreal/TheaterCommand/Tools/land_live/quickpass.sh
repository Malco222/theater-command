#!/bin/bash
# The quick way past a land battle's quiet stretches (release 2, row quickpass): Battle/LandMoments' scout and clock (the
# game's own code, no engine) played frame by frame against the game's own rules bundle (land_quickpass_test.cpp says what
# it holds; run Tools/build_land_rules.sh first if the rules have changed). At the Mac's fastest and slowest, stopped by a
# key at every stage, and with rules that do not answer. Usage: quickpass.sh [battle att|def ...]; half a minute a battle.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
FILES=("$HERE/land_quickpass_test.cpp" "$SRC/Battle/LandMoments.cpp" "$SRC/Battle/LandFeed.cpp" "$SRC/Battle/LandJson.cpp")
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/land_quickpass_test" & GCC=$!
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/land_quickpass_test_clang"
fi
wait $GCC
[ $# -gt 0 ] || set -- normandy-1944 att prokhorovka-1943 def
STATUS=0
while [ $# -ge 2 ]; do
  play() { node "$HERE/quickpass-rules.mjs" "$ROOT/Content/Rules/land-rules.js" "$OUT/land_quickpass_test" "$KEY" "$ME" "$@"; }
  KEY="$1"; ME="$2"; shift 2
  play 0.11 0 170 || STATUS=1
  play 0.26 0 170 || STATUS=1
  # (a key at every stage; on rules five times as slow, the scout is still out by then)
  for STOP in 0.1 0.4 2.5; do play 0.2 "$STOP" 40 || STATUS=1; done
  for STOP in 0.4 0.8 1.2; do play 1.3 "$STOP" 40 || STATUS=1; done
  play 4 0 60 || STATUS=1
  play 0.2 0 25 deaf || STATUS=1
done
exit $STATUS
