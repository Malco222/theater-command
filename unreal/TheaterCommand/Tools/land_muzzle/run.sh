#!/bin/bash
# The filmed shots of a land battle's big guns: the cloud test (land_muzzle_test.cpp says what it holds). The effects kit's
# own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and -ffp-contract=off (the
# Mac's Unreal toolchain passes it), run with the game's recipes; and M_LandFilm's text by a shader compiler.
#
#     Tools/land_muzzle/run.sh [out folder]          (default ${TMPDIR:-/tmp}/land_muzzle)
#
# LAND_MUZZLE_ONE=g++ builds with one compiler only. LAND_MUZZLE_BEFORE=<folder with an older kit's Effects/ and
# Battle/LandJson.*>: holds to that kit's sum in place of the one in golden-film-off.txt.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPES=("$ROOT/Content/Effects/battle-fx.json" "$ROOT/Content/Effects/battle-fx-guns.json" "$ROOT/Content/Effects/battle-fx-land-guns.json")
GOLDEN="$HERE/golden-film-off.txt"
OUT="${1:-${TMPDIR:-/tmp}/land_muzzle}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"
cmp "$ROOT/Content/Effects/battle-fx-land-guns.json" "$REPO/tools/battle-fx/fx-land-guns.json" # (the kitchen's copy is the game's)

# One compiler: Build <compiler> <the kit's source folder> <name> [extra flags]
Build() {
  local CXX="$1" FROM="$2" NAME="$3" CORE
  shift 3
  # (nothing of the run before: a test that no longer compiles must fail, not run its old binary)
  rm -f "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" "$OUT/land_muzzle_$NAME"
  # (each file by itself, at once: the kit is the long one)
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Effects/TheaterFxCore.cpp" -o "$OUT/core_$NAME.o" &
  CORE=$!
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$FROM/Battle/LandJson.cpp" -o "$OUT/json_$NAME.o"
  nice -n 10 $CXX $FLAGS "$@" -I"$FROM" -c "$HERE/land_muzzle_test.cpp" -o "$OUT/test_$NAME.o"
  wait "$CORE"
  $CXX "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" -o "$OUT/land_muzzle_$NAME"
}

One() {
  Build "$1" "$SRC" "$2" && nice -n 10 "$OUT/land_muzzle_$2" "${RECIPES[@]}"
}

STATUS=0
NAMES=()
JOBS=()
for CXX in ${LAND_MUZZLE_ONE:-g++ clang++}; do
  if ! command -v "$CXX" > /dev/null 2>&1; then echo "no $CXX here: skipped"; continue; fi
  NAME="$(basename "$CXX")"
  One "$CXX" "$NAME" > "$OUT/$NAME.txt" 2>&1 &
  JOBS+=($!)
  NAMES+=("$NAME")
done
for I in "${!JOBS[@]}"; do
  wait "${JOBS[$I]}" || STATUS=1
  echo "== land_muzzle_test, ${NAMES[$I]}"
  cat "$OUT/${NAMES[$I]}.txt"
done
if [ -n "${LAND_MUZZLE_BEFORE:-}" ]; then
  Build g++ "$LAND_MUZZLE_BEFORE" before -DLAND_MUZZLE_BEFORE
  "$OUT/land_muzzle_before" "${RECIPES[@]}" > "$OUT/before.txt"
  GOLDEN="$OUT/before.txt"
fi
# (one compiler's sum only: the two lay a frame's last bits differently, as with every tool of the kit)
if [ -e "$OUT/g++.txt" ]; then
  if diff <(head -1 "$GOLDEN") <(grep -m 1 "^without filmed shots" "$OUT/g++.txt"); then
    echo "  ok   without filmed shots every frame is the same to the byte as before them"
  else
    echo "  FAIL without filmed shots the kit's frames are no longer those of $GOLDEN"
    STATUS=1
  fi
fi
if command -v glslangValidator > /dev/null 2>&1; then
  python3 "$HERE/../battle_fire/chip_check.py" burst || STATUS=1
else
  echo "no glslangValidator here: the shader is not compiled"
fi
if [ "$STATUS" -eq 0 ]; then echo "land_muzzle: all passed, in $OUT"; else echo "land_muzzle: FAILED, in $OUT"; fi
exit $STATUS
