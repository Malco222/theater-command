#!/bin/bash
# A soldier's own anti-tank weapon in a land battle (release 2, the row launchers): the cloud test, land_launchers_test.cpp
# says what it holds. The effects kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the
# strict flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), run with the game's recipe. About a minute.
#
#     Tools/land_launchers/run.sh [out folder]          (default ${TMPDIR:-/tmp}/land_launchers)
#
# LAND_LAUNCHERS_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OVER="$ROOT/Content/Effects/battle-fx-land-launchers.json"
OUT="${1:-${TMPDIR:-/tmp}/land_launchers}"
mkdir -p "$OUT"
cmp "$OVER" "$ROOT/../../tools/battle-fx/fx-land-launchers.json" # (the kitchen's copy is the game's)
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"

One() {
  local CXX="$1" NAME="$2" CORE
  # (nothing of the run before: a test that no longer compiles must fail, not run its old binary)
  rm -f "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" "$OUT/land_launchers_$NAME" "$OUT/land_rise_$NAME"
  nice -n 10 $CXX $FLAGS -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/core_$NAME.o" &
  CORE=$!
  nice -n 10 $CXX $FLAGS -I"$SRC" -c "$SRC/Battle/LandJson.cpp" -o "$OUT/json_$NAME.o"
  nice -n 10 $CXX $FLAGS -I"$SRC" -c "$HERE/land_launchers_test.cpp" -o "$OUT/test_$NAME.o"
  wait "$CORE"
  $CXX "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" -o "$OUT/land_launchers_$NAME"
  nice -n 10 "$OUT/land_launchers_$NAME" "$ROOT/Content/Effects/battle-fx.json" "$OVER" || return 1
  # The man who crawls up to the round he fires (land_rise_test.cpp), on both recorded battles.
  local FILE RISE="" KEY RUNS=""
  for FILE in "$HERE/land_rise_test.cpp" "$SRC/Battle/LandMen.cpp" "$SRC/Battle/LandMenCrouch.cpp" "$SRC/Battle/LandFeed.cpp"; do
    nice -n 10 $CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Wno-sign-conversion -Werror -I"$SRC" -c "$FILE" -o "$OUT/$(basename "$FILE" .cpp)_$NAME.o"
    RISE="$RISE $OUT/$(basename "$FILE" .cpp)_$NAME.o"
  done
  $CXX $RISE "$OUT/json_$NAME.o" -pthread -o "$OUT/land_rise_$NAME"
  for KEY in normandy-1944 prokhorovka-1943; do
    nice -n 10 "$OUT/land_rise_$NAME" "$ROOT/Content/Models/Soldiers" "$ROOT/Content/Data/LandBattles/armies.json" "$ROOT/Content/Data/LandBattles/$KEY.json" > "$OUT/$KEY-$NAME.txt" 2>&1 &
    RUNS="$RUNS $!:$KEY"
  done
  local BAD=0 RUN
  for RUN in $RUNS; do
    wait "${RUN%%:*}" || BAD=1
    cat "$OUT/${RUN##*:}-$NAME.txt"
  done
  return $BAD
}

STATUS=0
NAMES=()
JOBS=()
for CXX in ${LAND_LAUNCHERS_ONE:-g++ clang++}; do
  if ! command -v "$CXX" > /dev/null 2>&1; then echo "no $CXX here: skipped"; continue; fi
  One "$CXX" "$CXX" > "$OUT/$CXX.txt" 2>&1 &
  JOBS+=($!)
  NAMES+=("$CXX")
done
for I in "${!JOBS[@]}"; do
  wait "${JOBS[$I]}" || STATUS=1
  echo "== land_launchers_test, ${NAMES[$I]}"
  cat "$OUT/${NAMES[$I]}.txt"
done
if [ "$STATUS" -eq 0 ]; then echo "land_launchers: all passed, in $OUT"; else echo "land_launchers: FAILED, in $OUT"; fi
exit $STATUS
