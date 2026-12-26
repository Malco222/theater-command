#!/bin/bash
# Smoke, dust and flung earth in the day's own light (release 2, the row daysmoke): the cloud test, land_day_smoke_test.cpp
# says what it holds. The effects kit's own code (Effects/TheaterFxCore) and Battle/LandDay, no engine, built with g++ and
# clang++ under the strict flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), run with the game's recipe.
#
#     Tools/land_day_smoke/run.sh [out folder]          (default ${TMPDIR:-/tmp}/land_day_smoke)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/land_day_smoke}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"
One() {
  local CXX="$1" F O OBJS="" JOBS=()
  for F in "$SRC/Effects/TheaterFxCore.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/LandDay.cpp" "$HERE/land_day_smoke_test.cpp"; do
    O="$OUT/$(basename "$F" .cpp)_$CXX.o"
    OBJS="$OBJS $O"
    nice -n 10 "$CXX" $FLAGS -I"$SRC" -c "$F" -o "$O" &
    JOBS+=($!)
  done
  for F in "${JOBS[@]}"; do wait "$F" || return 1; done
  "$CXX" $OBJS -o "$OUT/test_$CXX" && nice -n 10 "$OUT/test_$CXX" "$ROOT/Content/Effects/battle-fx.json" "$ROOT/Content/Effects/battle-fx-land-screen.json"
}
STATUS=0
JOBS=()
NAMES=()
for CXX in g++ clang++; do
  command -v "$CXX" > /dev/null 2>&1 || { echo "no $CXX here: skipped"; continue; }
  One "$CXX" > "$OUT/$CXX.txt" 2>&1 &
  JOBS+=($!)
  NAMES+=("$CXX")
done
for I in "${!JOBS[@]}"; do
  wait "${JOBS[$I]}" || STATUS=1
  echo "== land_day_smoke_test, ${NAMES[$I]}"
  cat "$OUT/${NAMES[$I]}.txt"
done
if [ "$STATUS" -eq 0 ]; then echo "land_day_smoke: all passed, in $OUT"; else echo "land_day_smoke: FAILED, in $OUT"; fi
exit $STATUS
