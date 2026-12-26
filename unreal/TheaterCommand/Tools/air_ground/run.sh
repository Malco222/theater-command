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
# AIR_GROUND_NO_PAINT=1 leaves out the painter (it builds the air show's files, about a minute), AIR_GROUND_NO_TOWN=1 the
# town on streets of its own and the country as it lies (air_town_test.cpp's and air_country_test.cpp's heads; some minutes).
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
if [ "${AIR_GROUND_NO_TOWN:-}" != "1" ]; then
  # (the town on streets of its own, AIR-SCENE.md item 172, and the country as it lies, item 174: air_town_test's and
  # air_country_test's heads; both compilers' words and digests alike)
  town() {
    local CC="$1" TAG="$2" EXTRA="$3" F
    mkdir -p "$OUT/$TAG/town"
    for F in Battle/AirLandClimate Battle/AirLand Battle/AirFeed Battle/AirShow Battle/AirShowTroops Battle/AirMarks Battle/ShipGuns Battle/AirSky Effects/TheaterFxCore; do
      echo "$F"
    done | xargs -P 2 -I{} sh -c "nice -n 10 $CC -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror $EXTRA -I'$SRC' -c '$SRC/{}.cpp' -o '$OUT/$TAG/town/'\$(basename {}).o" || return 1
    nice -n 10 $CC -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror $EXTRA -I"$SRC" "$HERE/air_town_test.cpp" "$OUT/$TAG/town/"*.o -o "$OUT/air_town_test_$TAG" -pthread || return 1
    nice -n 10 "$OUT/air_town_test_$TAG" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$ROOT/Content/Data/AirGround/towns.json" "$SRC" > "$OUT/$TAG/town.txt"
  }
  # (after town, with its object files)
  country() {
    local CC="$1" TAG="$2" EXTRA="$3"
    nice -n 10 $CC -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror $EXTRA -I"$SRC" "$HERE/air_country_test.cpp" "$OUT/$TAG/town/"*.o -o "$OUT/air_country_test_$TAG" -pthread || return 1
    nice -n 10 "$OUT/air_country_test_$TAG" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$ROOT/Content/Data/AirGround/towns.json" "$SRC" > "$OUT/$TAG/country.txt"
  }
  # (the craters bombs leave on it, item 195: air_crater_test's head; after town, with its object files)
  crater() {
    local CC="$1" TAG="$2" EXTRA="$3"
    nice -n 10 $CC -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror $EXTRA -I"$SRC" "$HERE/air_crater_test.cpp" "$OUT/$TAG/town/"*.o -o "$OUT/air_crater_test_$TAG" -pthread || return 1
    nice -n 10 "$OUT/air_crater_test_$TAG" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$ROOT/Content/Data/AirGround/towns.json" "$SRC" > "$OUT/$TAG/crater.txt"
  }
  BUILT=()
  for CC in ${AIR_GROUND_ONE:-g++ clang++}; do
    command -v "$CC" > /dev/null 2>&1 || continue
    TAG=gcc
    EXTRA=""
    if [ "$CC" = "clang++" ]; then TAG=clang; EXTRA="-Wunreachable-code-aggressive"; fi
    echo "== air_town_test, $CC"
    if town "$CC" "$TAG" "$EXTRA"; then echo "  ok   the town on its own streets"; else grep "FAIL" "$OUT/$TAG/town.txt" || echo "  FAIL it does not build"; STATUS=1; fi
    echo "== air_country_test, $CC"
    if country "$CC" "$TAG" "$EXTRA"; then echo "  ok   the country as it lies"; else grep "FAIL" "$OUT/$TAG/country.txt" || echo "  FAIL it does not build"; STATUS=1; fi
    echo "== air_crater_test, $CC"
    if crater "$CC" "$TAG" "$EXTRA"; then echo "  ok   the craters bombs leave on it"; else grep "FAIL" "$OUT/$TAG/crater.txt" || echo "  FAIL it does not build"; STATUS=1; fi
    BUILT+=("$TAG")
  done
  if [ "${#BUILT[@]}" -eq 2 ]; then
    for WHAT in town country crater; do
      if diff "$OUT/gcc/$WHAT.txt" "$OUT/clang/$WHAT.txt" > "$OUT/$WHAT.diff"; then
        echo "  ok   g++ and clang++ paint the same $WHAT"
      else
        echo "  FAIL g++ and clang++ paint another $WHAT (see $OUT/$WHAT.diff)"
        STATUS=1
      fi
    done
  fi
fi
if [ "$STATUS" -eq 0 ]; then echo "air_ground: all passed, in $OUT"; else echo "air_ground: FAILED, in $OUT"; fi
exit $STATUS
