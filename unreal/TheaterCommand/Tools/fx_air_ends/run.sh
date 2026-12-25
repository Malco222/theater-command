#!/bin/bash
# The ends of the air battle's smoke trails and the ground bursts of its bombs (Brian's Mac, 24 December: a black trail
# ending in a straight cut like a slab, and a city's bomb smoke in square bars; AIR-SCENE.md items 140 and 141): the
# effects kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and
# -ffp-contract=off (the Mac's Unreal toolchain passes it), run with the game's recipe, and the two compilers held to
# each other.
#
#     Tools/fx_air_ends/run.sh [out folder]          (default ${TMPDIR:-/tmp}/fx_air_ends)
#
# What it checks: air_ends_test.cpp's head. FX_AIR_ENDS_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPE="$ROOT/Content/Effects/battle-fx.json"
OUT="${1:-${TMPDIR:-/tmp}/fx_air_ends}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Werror"
STATUS=0
BUILT=()
for CC in ${FX_AIR_ENDS_ONE:-g++ clang++}; do
  if ! command -v "$CC" > /dev/null 2>&1; then
    echo "no $CC here: skipped"
    continue
  fi
  TAG=gcc
  EXTRA=""
  if [ "$CC" = "clang++" ]; then TAG=clang; EXTRA="-Wunreachable-code-aggressive -Wno-sign-conversion"; fi
  # (clang's -Wconversion takes in -Wsign-conversion, which the kit has never been held to; g++'s does not)
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/core_$TAG.o"
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" -c "$SRC/Battle/LandJson.cpp" -o "$OUT/json_$TAG.o"
  nice -n 10 $CC $FLAGS $EXTRA -Wno-keyword-macro -I"$SRC" "$HERE/air_ends_test.cpp" "$OUT/core_$TAG.o" "$OUT/json_$TAG.o" -o "$OUT/air_ends_test_$TAG" 2>&1 | grep -v "keyword-macro" || true
  mkdir -p "$OUT/$TAG"
  echo "== air_ends_test, $CC"
  nice -n 10 "$OUT/air_ends_test_$TAG" "$RECIPE" | tee "$OUT/$TAG/test.txt" || STATUS=1
  BUILT+=("$TAG")
done
if [ "${#BUILT[@]}" -eq 2 ]; then
  # (the checks and their verdicts, not the sizes measured beside them: the two compilers' floating point lays a trail's
  # last bits differently, and seconds on its pieces lie centimetres apart, as with every tool of the kit)
  Strip() { cut -c1-95 "$1" | sed -E 's/ +$//' | grep -v "clouds of a size\|^[0-9]* checks"; tail -n 1 "$1"; }
  if diff <(Strip "$OUT/gcc/test.txt") <(Strip "$OUT/clang/test.txt") > "$OUT/compilers.diff"; then
    echo "  ok   g++ and clang++ print the same checks"
  else
    echo "  FAIL g++ and clang++ differ (see $OUT/compilers.diff)"
    STATUS=1
  fi
fi
# (the scene's side, which no compiler here builds: a trail that passes the clouds' base is handed over, not stopped and
# started, and what it left in the kit it came from hears how it goes on)
for LINE in 'if (!HandTrail(*On, *Kit, Now, E.Key, At, Velocity))' 'On->Kit->TrailTell(*On->From, E.Key);' 'On.Kit->TrailTell(*On.From, E.Key);' 'TEXT("TheaterAirOldTrailEnds")'; do
  if grep -qF "$LINE" "$SRC/Battle/AirBattle.cpp"; then echo "  ok   AirBattle.cpp: $LINE"; else echo "  FAIL AirBattle.cpp lacks: $LINE"; STATUS=1; fi
done
if [ "$STATUS" -eq 0 ]; then echo "fx_air_ends: all passed, in $OUT"; else echo "fx_air_ends: FAILED, in $OUT"; fi
exit $STATUS
