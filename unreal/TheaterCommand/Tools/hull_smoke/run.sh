#!/bin/bash
# Smoke out of a ship's own openings (hull_smoke_test.cpp says what it holds; AIR-SCENE.md item 177): the effects kit's own code
# (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and -ffp-contract=off (the Mac's Unreal
# toolchain passes it), run with the game's recipes and the game's table of openings.
#
#     Tools/hull_smoke/run.sh [out folder]          (default ${TMPDIR:-/tmp}/hull_smoke)
#
# HULL_SMOKE_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/hull_smoke}"
mkdir -p "$OUT"
One() {
  local CC="$1" EXTRA="" JOBS=() FILE
  # (clang's -Wconversion takes in -Wsign-conversion, which the kit has never been held to; g++'s does not)
  if [ "$CC" = "clang++" ]; then EXTRA="-Wno-sign-conversion -Wno-keyword-macro"; fi
  local FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion $EXTRA -Werror -I$SRC"
  for FILE in "$SRC/Effects/TheaterFxCore.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/ShipOpenings.cpp" "$HERE/hull_smoke_test.cpp"; do
    nice -n 10 $CC $FLAGS -c "$FILE" -o "$OUT/$CC-$(basename "$FILE" .cpp).o" &
    JOBS+=($!)
  done
  for FILE in "${JOBS[@]}"; do wait "$FILE"; done
  $CC "$OUT/$CC"-*.o -o "$OUT/hull_smoke_$CC"
  nice -n 10 "$OUT/hull_smoke_$CC" "$ROOT/Content" > "$OUT/$CC.txt"
}
JOBS=()
COMPILERS=(${HULL_SMOKE_ONE:-g++ clang++})
for CC in "${COMPILERS[@]}"; do
  One "$CC" &
  JOBS+=($!)
done
BAD=0
for K in "${!COMPILERS[@]}"; do
  DONE=0
  wait "${JOBS[$K]}" || DONE=$?
  echo "== hull_smoke_test, ${COMPILERS[$K]}"
  cat "$OUT/${COMPILERS[$K]}.txt" || true
  if [ "$DONE" -ne 0 ]; then echo "FAILED"; BAD=1; fi
done
exit "$BAD"
