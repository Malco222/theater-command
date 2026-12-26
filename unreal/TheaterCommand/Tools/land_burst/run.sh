#!/bin/bash
# The shell bursts of a land battle as moving pictures: the cloud test (land_burst_test.cpp says what it holds). The effects
# kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and -ffp-contract=off
# (the Mac's Unreal toolchain passes it), run with the game's recipe; and M_LandFilm's text by a shader compiler.
#
#     Tools/land_burst/run.sh [out folder]          (default ${TMPDIR:-/tmp}/land_burst)
#
# LAND_BURST_ONE=g++ builds with one compiler only. LAND_BURST_BEFORE=<folder with an older kit's Effects/ and
# Battle/LandJson.*>: holds to that kit's sum in place of the one in golden-film-off.txt.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPE="$ROOT/Content/Effects/battle-fx.json"
GOLDEN="$HERE/golden-film-off.txt"
OUT="${1:-${TMPDIR:-/tmp}/land_burst}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"

# One compiler: build <compiler> <the kit's source folder> <name> [extra flags]
Build() {
  local CXX="$1" FROM="$2" NAME="$3" CORE
  shift 3
  # (nothing of the run before: a test that no longer compiles must fail, not run its old binary)
  rm -f "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" "$OUT/land_burst_$NAME"
  # (each file by itself, at once: the kit is the long one)
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Effects/TheaterFxCore.cpp" -o "$OUT/core_$NAME.o" &
  CORE=$!
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Battle/LandJson.cpp" -o "$OUT/json_$NAME.o"
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$HERE/land_burst_test.cpp" -o "$OUT/test_$NAME.o"
  wait "$CORE"
  $CXX "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" -o "$OUT/land_burst_$NAME"
}

One() {
  Build "$1" "$SRC" "$2" && nice -n 10 "$OUT/land_burst_$2" "$RECIPE"
}

STATUS=0
NAMES=()
JOBS=()
for CXX in ${LAND_BURST_ONE:-g++ clang++}; do
  if ! command -v "$CXX" > /dev/null 2>&1; then echo "no $CXX here: skipped"; continue; fi
  NAME="$(basename "$CXX")"
  One "$CXX" "$NAME" > "$OUT/$NAME.txt" 2>&1 &
  JOBS+=($!)
  NAMES+=("$NAME")
done
for I in "${!JOBS[@]}"; do
  wait "${JOBS[$I]}" || STATUS=1
  echo "== land_burst_test, ${NAMES[$I]}"
  cat "$OUT/${NAMES[$I]}.txt"
done
if [ -n "${LAND_BURST_BEFORE:-}" ]; then
  Build g++ "$LAND_BURST_BEFORE" before -DLAND_BURST_BEFORE
  "$OUT/land_burst_before" "$RECIPE" > "$OUT/before.txt"
  GOLDEN="$OUT/before.txt"
fi
# (one compiler's sum only: the two lay a frame's last bits differently, as with every tool of the kit)
if [ -e "$OUT/g++.txt" ]; then
  if diff <(head -1 "$GOLDEN") <(grep -m 1 "^without filmed bursts" "$OUT/g++.txt"); then
    echo "  ok   without filmed bursts every frame is the same to the byte as before them"
  else
    echo "  FAIL without filmed bursts the kit's frames are no longer those of $GOLDEN"
    STATUS=1
  fi
fi
if command -v glslangValidator > /dev/null 2>&1; then
  python3 "$HERE/../battle_fire/chip_check.py" burst || STATUS=1
else
  echo "no glslangValidator here: the shader is not compiled"
fi
if [ "$STATUS" -eq 0 ]; then echo "land_burst: all passed, in $OUT"; else echo "land_burst: FAILED, in $OUT"; fi
exit $STATUS
