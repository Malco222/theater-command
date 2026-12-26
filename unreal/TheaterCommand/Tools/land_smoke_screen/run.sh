#!/bin/bash
# A smoke round's screen in a land battle (release 2, the row screenfilm): the cloud test, land_smoke_screen_test.cpp says what it
# holds. The effects kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and
# -ffp-contract=off (the Mac's Unreal toolchain passes it), run with the game's recipe.
#
#     Tools/land_smoke_screen/run.sh [out folder]          (default ${TMPDIR:-/tmp}/land_smoke_screen)
#
# LAND_SMOKE_SCREEN_ONE=g++ builds with one compiler only. LAND_SMOKE_SCREEN_BEFORE=<folder with an older kit's Effects/ and
# Battle/LandJson.*>: holds to that kit's sum in place of the one in golden-off.txt.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPE="$ROOT/Content/Effects/battle-fx.json"
OVER="$ROOT/Content/Effects/battle-fx-land-screen.json"
GOLDEN="$HERE/golden-off.txt"
OUT="${1:-${TMPDIR:-/tmp}/land_smoke_screen}"
mkdir -p "$OUT"
cmp "$OVER" "$ROOT/../../tools/battle-fx/fx-land-screen.json" # (the kitchen's copy is the game's)
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"

# One compiler: build <compiler> <the kit's source folder> <name> [extra flags]
Build() {
  local CXX="$1" FROM="$2" NAME="$3" CORE
  shift 3
  # (nothing of the run before: a test that no longer compiles must fail, not run its old binary)
  rm -f "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" "$OUT/land_smoke_screen_$NAME"
  # (each file by itself, at once: the kit is the long one)
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Effects/TheaterFxCore.cpp" -o "$OUT/core_$NAME.o" &
  CORE=$!
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Battle/LandJson.cpp" -o "$OUT/json_$NAME.o"
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$HERE/land_smoke_screen_test.cpp" -o "$OUT/test_$NAME.o"
  wait "$CORE"
  $CXX "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" -o "$OUT/land_smoke_screen_$NAME"
}

One() {
  Build "$1" "$SRC" "$2" && nice -n 10 "$OUT/land_smoke_screen_$2" "$RECIPE" "$OVER"
}

STATUS=0
NAMES=()
JOBS=()
for CXX in ${LAND_SMOKE_SCREEN_ONE:-g++ clang++}; do
  if ! command -v "$CXX" > /dev/null 2>&1; then echo "no $CXX here: skipped"; continue; fi
  NAME="$(basename "$CXX")"
  One "$CXX" "$NAME" > "$OUT/$NAME.txt" 2>&1 &
  JOBS+=($!)
  NAMES+=("$NAME")
done
for I in "${!JOBS[@]}"; do
  wait "${JOBS[$I]}" || STATUS=1
  echo "== land_smoke_screen_test, ${NAMES[$I]}"
  cat "$OUT/${NAMES[$I]}.txt"
done
if [ -n "${LAND_SMOKE_SCREEN_BEFORE:-}" ]; then
  Build g++ "$LAND_SMOKE_SCREEN_BEFORE" before -DLAND_SMOKE_SCREEN_BEFORE
  "$OUT/land_smoke_screen_before" "$RECIPE" > "$OUT/before.txt"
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
if [ "$STATUS" -eq 0 ]; then echo "land_smoke_screen: all passed, in $OUT"; else echo "land_smoke_screen: FAILED, in $OUT"; fi
exit $STATUS
