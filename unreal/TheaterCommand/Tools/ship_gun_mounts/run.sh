#!/bin/bash
# The light guns on the ships' models that turn (gun_mounts_test.cpp says what it holds; rows seagunsturn and flyShipGunsTurn):
# built with g++ and clang++ under the strict flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), no engine, run
# with the game's ship models. And the bigger guns along their sides, and any of them that is hit (side_guns_test.cpp; rows
# seasideguns and flyShipSideGuns, seagunsout and flyShipGunsOut).
#
#     Tools/ship_gun_mounts/run.sh [out folder]          (default ${TMPDIR:-/tmp}/ship_gun_mounts)
#
# GUN_MOUNTS_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/ship_gun_mounts}"
mkdir -p "$OUT"
One() {
  local CC="$1" EXTRA="" STRICT JOBS=() FILE
  # (clang's -Wconversion takes in -Wsign-conversion, which the older files here have never been held to; g++'s does not. The
  # ships' paint, which the models' reader wants, was never held to either)
  if [ "$CC" = "clang++" ]; then EXTRA="-Wno-sign-conversion"; fi
  for FILE in "$HERE/gun_mounts_test.cpp" "$HERE/side_guns_test.cpp" "$SRC/Battle/ShipGunMounts.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Effects/TheaterFxCore.cpp"; do
    STRICT="-Wconversion $EXTRA"
    if [ "$(basename "$FILE")" = ShipPaintCore.cpp ]; then STRICT=""; fi
    nice -n 10 $CC -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow $STRICT -Werror -I"$SRC" -c "$FILE" -o "$OUT/$CC-$(basename "$FILE" .cpp).o" &
    JOBS+=($!)
  done
  for FILE in "${JOBS[@]}"; do wait "$FILE"; done
  $CC "$OUT/$CC-side_guns_test.o" "$OUT/$CC-ShipGunMounts.o" "$OUT/$CC-LandJson.o" -o "$OUT/side_guns_$CC"
  FILE=$(ls "$OUT/$CC"-*.o | grep -v side_guns_test)
  $CC $FILE -lz -o "$OUT/gun_mounts_$CC"
  FILE=0
  nice -n 10 "$OUT/gun_mounts_$CC" "$ROOT/Content/Models/Ships/Fine/" > "$OUT/$CC.txt" || FILE=1
  nice -n 10 "$OUT/side_guns_$CC" "$ROOT/Content/Models/Ships/Mounts/" >> "$OUT/$CC.txt" || FILE=1
  return "$FILE"
}
JOBS=()
COMPILERS=(${GUN_MOUNTS_ONE:-g++ clang++})
for CC in "${COMPILERS[@]}"; do
  One "$CC" &
  JOBS+=($!)
done
BAD=0
for K in "${!COMPILERS[@]}"; do
  DONE=0
  wait "${JOBS[$K]}" || DONE=$?
  echo "== gun_mounts_test, ${COMPILERS[$K]}"
  cat "$OUT/${COMPILERS[$K]}.txt" || true
  if [ "$DONE" -ne 0 ]; then echo "FAILED"; BAD=1; fi
done
exit "$BAD"
