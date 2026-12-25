#!/bin/bash
# The effects kit's quicker way (Battle::SetBrisk, tc.Speed.BriskPuffs) lays the same picture as the kit does without
# it, to the last bit: the kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the
# strict flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), a made battle on land, in the air and at
# sea told to two kits side by side.
#
#     Tools/fx_brisk/run.sh [out folder]          (default ${TMPDIR:-/tmp}/fx_brisk)
#
# What it checks: fx_brisk_test.cpp's head. FX_BRISK_ONE=g++ builds with one compiler only. The three battles of a
# compiler run at once, so the time lines are best read from one battle alone: fx_brisk_test's third word.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/fx_brisk}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Werror"
STATUS=0
for CC in ${FX_BRISK_ONE:-g++ clang++}; do
  if ! command -v "$CC" > /dev/null 2>&1; then
    echo "no $CC here: skipped"
    continue
  fi
  TAG=gcc
  EXTRA=""
  if [ "$CC" = "clang++" ]; then TAG=clang; EXTRA="-Wunreachable-code-aggressive -Wno-sign-conversion"; fi
  # (clang's -Wconversion takes in -Wsign-conversion, which the kit has never been held to; g++'s does not)
  JOBS=()
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/core_$TAG.o" & JOBS+=($!)
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" -c "$SRC/Battle/LandJson.cpp" -o "$OUT/json_$TAG.o" & JOBS+=($!)
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" -c "$HERE/fx_brisk_test.cpp" -o "$OUT/test_$TAG.o" & JOBS+=($!)
  for J in "${JOBS[@]}"; do wait "$J"; done
  $CC "$OUT/test_$TAG.o" "$OUT/core_$TAG.o" "$OUT/json_$TAG.o" -o "$OUT/fx_brisk_test_$TAG"
  JOBS=()
  for BATTLE in land air sea; do
    nice -n 10 "$OUT/fx_brisk_test_$TAG" "$ROOT/Content/Effects/battle-fx.json" "$ROOT/Content/Effects" "$BATTLE" > "$OUT/$BATTLE-$TAG.txt" 2>&1 & JOBS+=($!)
  done
  for J in "${JOBS[@]}"; do wait "$J" || STATUS=1; done
  echo "== fx_brisk_test, $CC"
  cat "$OUT/land-$TAG.txt" "$OUT/air-$TAG.txt" "$OUT/sea-$TAG.txt"
done
if [ "$STATUS" -eq 0 ]; then echo "fx_brisk: all passed, in $OUT"; else echo "fx_brisk: FAILED, in $OUT"; fi
exit $STATUS
