#!/bin/bash
# A burnt-out tank's black smoke in a land battle (release 2, the row tanksmoke): the cloud test, land_column_test.cpp says what it
# holds. The effects kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and
# -ffp-contract=off (the Mac's Unreal toolchain passes it), run with the game's recipe.
#
#     Tools/land_column/run.sh [out folder]          (default ${TMPDIR:-/tmp}/land_column)
#
# LAND_COLUMN_ONE=g++ builds with one compiler only. LAND_COLUMN_BEFORE=<folder with an older kit's Effects/ and
# Battle/LandJson.*>: holds to that kit's sum in place of the one in golden-off.txt.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPE="$ROOT/Content/Effects/battle-fx.json"
OVER="$ROOT/Content/Effects/battle-fx-land-column.json"
GOLDEN="$HERE/golden-off.txt"
OUT="${1:-${TMPDIR:-/tmp}/land_column}"
mkdir -p "$OUT"
cmp "$OVER" "$ROOT/../../tools/battle-fx/fx-land-column.json" # (the kitchen's copy is the game's)
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"

# One compiler: build <compiler> <the kit's source folder> <name> [extra flags]
Build() {
  local CXX="$1" FROM="$2" NAME="$3" CORE
  shift 3
  # (nothing of the run before: a test that no longer compiles must fail, not run its old binary)
  rm -f "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" "$OUT/land_column_$NAME"
  # (each file by itself, at once: the kit is the long one)
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Effects/TheaterFxCore.cpp" -o "$OUT/core_$NAME.o" &
  CORE=$!
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Battle/LandJson.cpp" -o "$OUT/json_$NAME.o"
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$HERE/land_column_test.cpp" -o "$OUT/test_$NAME.o"
  wait "$CORE"
  $CXX "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" -o "$OUT/land_column_$NAME"
}

One() {
  Build "$1" "$SRC" "$2" && nice -n 10 "$OUT/land_column_$2" "$RECIPE" "$OVER"
}

STATUS=0
NAMES=()
JOBS=()
for CXX in ${LAND_COLUMN_ONE:-g++ clang++}; do
  if ! command -v "$CXX" > /dev/null 2>&1; then echo "no $CXX here: skipped"; continue; fi
  NAME="$(basename "$CXX")"
  One "$CXX" "$NAME" > "$OUT/$NAME.txt" 2>&1 &
  JOBS+=($!)
  NAMES+=("$NAME")
done
for I in "${!JOBS[@]}"; do
  wait "${JOBS[$I]}" || STATUS=1
  echo "== land_column_test, ${NAMES[$I]}"
  cat "$OUT/${NAMES[$I]}.txt"
done
if [ -n "${LAND_COLUMN_BEFORE:-}" ]; then
  Build g++ "$LAND_COLUMN_BEFORE" before -DLAND_COLUMN_BEFORE
  "$OUT/land_column_before" "$RECIPE" > "$OUT/before.txt"
  GOLDEN="$OUT/before.txt"
fi
# (one compiler's sum only: the two lay a frame's last bits differently, as with every tool of the kit)
if [ -e "$OUT/g++.txt" ]; then
  if diff <(head -1 "$GOLDEN") <(grep -m 1 "^without the overlay" "$OUT/g++.txt"); then
    echo "  ok   without the overlay every frame is the same to the byte as before the row"
  else
    echo "  FAIL without the overlay the kit's frames are no longer those of $GOLDEN"
    STATUS=1
  fi
fi
if [ "$STATUS" -eq 0 ]; then echo "land_column: all passed, in $OUT"; else echo "land_column: FAILED, in $OUT"; fi
exit $STATUS
