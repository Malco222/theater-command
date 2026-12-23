#!/bin/bash
# The worn steel's cloud test, and its scars' (rows "shipgrit" and "shipscars"; Battle/ShipGritCore.h, Battle/ShipScarCore.h,
# Battle/ShipGritInk.inl). No Unreal and no graphics chip:
#   - grit_test: what each finer ship's points hand the ink and what the ink makes of them, with g++ and clang++ and once more
#     with g++'s address and undefined-behaviour checkers;
#   - ink_check: the text that Tools/build_content.py gives the material, with the pins it wires, compiled as C++;
#   - look: the picture maker built, and one ship drawn with it as she is, worn, and worn and hit, into OUT, to be looked at.
# Usage: Tools/ship_grit/run.sh     (SHIP_GRIT_OUT: where to build, /tmp/ship_grit by itself)
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
SHIPS="$ROOT/Content/Models/Ships/Fine"
OUT="${SHIP_GRIT_OUT:-${TMPDIR:-/tmp}/ship_grit}"
mkdir -p "$OUT"
STATUS=0
step() {
  local NAME="$1"
  shift
  echo "== $NAME"
  if "$@"; then echo "== $NAME: passed"; else echo "== $NAME: FAILED"; STATUS=1; fi
}
PARTS=("$SRC/Battle/ShipDecks.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
FLAGS=(-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror "-I$SRC" "-I$HERE")
rm -f "$OUT"/grit_test* "$OUT/look"
for CXX in g++ clang++; do
  step "grit_test, $CXX (build)" "$CXX" "${FLAGS[@]}" "$HERE/grit_test.cpp" "${PARTS[@]}" -lz -o "$OUT/grit_test_$CXX"
  if [ -x "$OUT/grit_test_$CXX" ]; then step "grit_test, $CXX" "$OUT/grit_test_$CXX" "$SRC" "$SHIPS"; fi
done
step "grit_test, checkers (build)" g++ "${FLAGS[@]}" -g -fsanitize=address,undefined -fno-sanitize-recover=all "$HERE/grit_test.cpp" "${PARTS[@]}" -lz -o "$OUT/grit_test_checked"
if [ -x "$OUT/grit_test_checked" ]; then step "grit_test, checkers" "$OUT/grit_test_checked" "$SRC" "$SHIPS"; fi
step "ink_check" python3 -B "$HERE/ink_check.py" "$OUT/ink"
step "look (build)" g++ "${FLAGS[@]}" "$HERE/look.cpp" "${PARTS[@]}" -lz -lpthread -o "$OUT/look"
if [ -x "$OUT/look" ]; then
  for STRONG in 0 1; do
    step "look (a battleship, worn $STRONG)" "$OUT/look" "$SHIPS" Battleship_UK "$OUT/worn$STRONG.ppm" "$STRONG" 1000 460 2 75 -75 16 25 0 8 44
  done
  step "look (the same, hit)" "$OUT/look" "$SHIPS" Battleship_UK "$OUT/hit.ppm" 1 1000 460 2 75 -75 16 25 0 8 44 32 28 burst 30 1 bomb500 side 45 4 -1 how150 side 5 0 -1 torpedo fire -20 -1 8
fi
[ $STATUS -eq 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $STATUS
