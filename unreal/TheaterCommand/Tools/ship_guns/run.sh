#!/bin/bash
# The light guns of a ship seen from near (ship_guns_test.cpp says what it holds; rows seaguns and flyShipGuns): the effects kit's own code
# (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and -ffp-contract=off (the Mac's Unreal
# toolchain passes it), run with the game's recipes and the game's ship models.
#
#     Tools/ship_guns/run.sh [out folder]          (default ${TMPDIR:-/tmp}/ship_guns)
#
# SHIP_GUNS_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/ship_guns}"
mkdir -p "$OUT"
One() {
  local CC="$1" EXTRA="" JOBS=() FILE
  # (clang's -Wconversion takes in -Wsign-conversion, which the kit has never been held to; g++'s does not)
  if [ "$CC" = "clang++" ]; then EXTRA="-Wno-sign-conversion -Wno-keyword-macro"; fi
  local FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion $EXTRA -Werror -I$SRC"
  for FILE in "$SRC/Effects/TheaterFxCore.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/ShipGunMounts.cpp" "$HERE/ship_guns_test.cpp"; do
    nice -n 10 $CC $FLAGS -c "$FILE" -o "$OUT/$CC-$(basename "$FILE" .cpp).o" &
    JOBS+=($!)
  done
  for FILE in "${JOBS[@]}"; do wait "$FILE"; done
  $CC "$OUT/$CC"-*.o -o "$OUT/ship_guns_$CC"
  nice -n 10 "$OUT/ship_guns_$CC" "$ROOT/Content" > "$OUT/$CC.txt"
}
JOBS=()
COMPILERS=(${SHIP_GUNS_ONE:-g++ clang++})
for CC in "${COMPILERS[@]}"; do
  One "$CC" &
  JOBS+=($!)
done
BAD=0
for K in "${!COMPILERS[@]}"; do
  DONE=0
  wait "${JOBS[$K]}" || DONE=$?
  echo "== ship_guns_test, ${COMPILERS[$K]}"
  cat "$OUT/${COMPILERS[$K]}.txt" || true
  if [ "$DONE" -ne 0 ]; then echo "FAILED"; BAD=1; fi
done
exit "$BAD"
