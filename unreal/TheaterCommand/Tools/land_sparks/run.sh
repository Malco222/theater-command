#!/bin/bash
# The land battles' thin tracers and the tank shots seen on their way (release 2, the row landtracers), checked with the
# game's own code and no engine: see land_sparks_test.cpp. Usage: Tools/land_sparks/run.sh [recording.json ...]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_SPARKS_OUT:-${TMPDIR:-/tmp}/land_sparks}"
mkdir -p "$OUT"
for F in battle-fx battle-fx-land-tracers; do python3 -I "$REPO/tools/battle-fx/preview/flatten.py" "$ROOT/Content/Effects/$F.json" > "$OUT/$F.txt"; done
cmp "$ROOT/Content/Effects/battle-fx-land-tracers.json" "$REPO/tools/battle-fx/fx-land-tracers.json" # (the kitchen's copy is the game's)
CORES="$SRC/Battle/LandJson.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandPlay.cpp $SRC/Effects/TheaterFxCore.cpp"
if [ "$#" -eq 0 ]; then set -- "$ROOT"/Content/Data/LandBattles/{prokhorovka-1943,normandy-1944}.json; fi
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wno-sign-conversion -Werror -ffp-contract=off"
Build() {
  mkdir -p "$OUT/$1"
  for F in $CORES "$HERE/land_sparks_test.cpp"; do $1 $FLAGS -I"$SRC" -c "$F" -o "$OUT/$1/$(basename "$F" .cpp).o"; done
  $1 "$OUT/$1"/*.o -o "$OUT/test_$1"
}
CCS=()
for CC in g++ clang++; do command -v "$CC" > /dev/null 2>&1 && CCS+=("$CC"); done
PIDS=()
for CC in "${CCS[@]}"; do Build "$CC" & PIDS+=($!); done
for P in "${PIDS[@]}"; do wait "$P"; done
STATUS=0
for CC in "${CCS[@]}"; do
  echo "== $CC"
  "$OUT/test_$CC" "$OUT/battle-fx.txt" "$OUT/battle-fx-land-tracers.txt" "$@" || STATUS=1
done
exit $STATUS
