#!/bin/bash
# The ground's climate under a raid with no stage, its cloud test (Battle/AirLandClimate, read by Battle/AirLand and
# AAirBattle; the Pacific mends of 15 December 2026): the choosing (place and month to climate, season and paint) built
# with g++ and clang++ under the strict flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), the two
# compilers held to each other; then the painter itself over Bremen's board, held to b519bae2's painter to the byte, and
# with the rims its pictures have had since 54767a26 (AIR-SCENE.md item 127) to that commit's.
#
#     Tools/air_ground/run.sh [out folder]          (default ${TMPDIR:-/tmp}/air_ground)
#
# What it checks: air_ground_test.cpp's head. AIR_GROUND_ONE=g++ builds the choosing with one compiler only;
# AIR_GROUND_NO_PAINT=1 leaves out the painter (it builds the air show's files, about a minute).
#
# data/paint-europe-b519bae2.txt was made by the same test built against b519bae2's own files:
#     git archive b519bae2 unreal/TheaterCommand/Source/TheaterCommand/Battle unreal/TheaterCommand/Source/TheaterCommand/Effects | tar -x -C <base>
#     g++ -std=c++20 -O2 -ffp-contract=off -DAIR_GROUND_BASE -DAIR_GROUND_PAINT -I<base>/unreal/TheaterCommand/Source/TheaterCommand \
#         Tools/air_ground/air_ground_test.cpp <base>/.../Battle/{AirLand,AirFeed,AirShow,AirShowTroops,AirMarks,ShipGuns,AirSky}.cpp \
#         <base>/.../Effects/TheaterFxCore.cpp -o base_test
#     base_test --paint Content/Data/AirBattles/bremen-b17.json Content/Data/AirGround/towns.json
# data/paint-rims-54767a26.txt is what 54767a26's painter gives for the lines "with its pictures' rims" and "as ... in December".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/air_ground}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Werror"
STATUS=0
BUILT=()
for CC in ${AIR_GROUND_ONE:-g++ clang++}; do
  if ! command -v "$CC" > /dev/null 2>&1; then
    echo "no $CC here: skipped"
    continue
  fi
  TAG=gcc
  EXTRA=""
  if [ "$CC" = "clang++" ]; then TAG=clang; EXTRA="-Wunreachable-code-aggressive"; fi
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" "$HERE/air_ground_test.cpp" "$SRC/Battle/AirLandClimate.cpp" -o "$OUT/air_ground_test_$TAG"
  mkdir -p "$OUT/$TAG"
  echo "== air_ground_test, $CC"
  nice -n 10 "$OUT/air_ground_test_$TAG" | tee "$OUT/$TAG/test.txt" || STATUS=1
  BUILT+=("$TAG")
done
if [ "${#BUILT[@]}" -eq 2 ]; then
  if diff "$OUT/gcc/test.txt" "$OUT/clang/test.txt" > "$OUT/compilers.diff"; then
    echo "  ok   g++ and clang++ print the same checks and choices"
  else
    echo "  FAIL g++ and clang++ differ (see $OUT/compilers.diff)"
    STATUS=1
  fi
fi
if [ "${AIR_GROUND_NO_PAINT:-}" != "1" ]; then
  # (the painter as the air show's own tests build it: their flags, the files AirLand and its book reader need)
  CXX="${CXX:-g++}"
  echo "== the painter over Bremen's board, $CXX"
  nice -n 10 $CXX -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror -DAIR_GROUND_PAINT -I"$SRC" \
    "$HERE/air_ground_test.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" \
    "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_ground_paint"
  nice -n 10 "$OUT/air_ground_paint" --paint "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$ROOT/Content/Data/AirGround/towns.json" \
    "$HERE/data/paint-europe-b519bae2.txt" "$HERE/data/paint-rims-54767a26.txt" | tee "$OUT/paint.txt" || STATUS=1
fi
if [ "$STATUS" -eq 0 ]; then echo "air_ground: all passed, in $OUT"; else echo "air_ground: FAILED, in $OUT"; fi
exit $STATUS
