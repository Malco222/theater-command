#!/bin/bash
# The ships' plating in the cloud (the row "shipplates"; Battle/ShipPlateInk.inl, Battle/ShipPlateCore.h). No Unreal and no
# graphics chip:
#   - plate_test: every finer ship's own points through the ink, near and far, with g++ and clang++ and once more with g++'s
#     address and undefined-behaviour checkers;
#   - fit: the program that prints the table's rows off the models, built;
#   - ink_check (Tools/ship_grit): the text that Tools/build_content.py gives the material, with the pins it wires, as C++;
#   - chip_check: the same text through a real shader compiler, where there is one (Ubuntu's glslang-tools), told if not.
# To look at it: Tools/ship_grit/look.cpp with "plates 1", and Tools/fleet_sea/look.cpp with "plates=1", in a sea.
# Usage: Tools/ship_plate/run.sh     (SHIP_PLATE_OUT: where to build, /tmp/ship_plate by itself)
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
SHIPS="$ROOT/Content/Models/Ships/Fine"
HOLES="$ROOT/Content/Data/Battle/ship-openings.json"
OUT="${SHIP_PLATE_OUT:-${TMPDIR:-/tmp}/ship_plate}"
mkdir -p "$OUT"
STATUS=0
step() {
  local NAME="$1"
  shift
  echo "== $NAME"
  if "$@"; then echo "== $NAME: passed"; else echo "== $NAME: FAILED"; STATUS=1; fi
}
PARTS=("$SRC/Battle/ShipOpenings.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
FLAGS=(-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror "-I$SRC" "-I$HERE")
rm -f "$OUT"/plate_test* "$OUT/fit"
for CXX in g++ clang++; do
  step "plate_test, $CXX (build)" "$CXX" "${FLAGS[@]}" "$HERE/plate_test.cpp" "${PARTS[@]}" -lz -o "$OUT/plate_test_$CXX"
  if [ -x "$OUT/plate_test_$CXX" ]; then step "plate_test, $CXX" "$OUT/plate_test_$CXX" "$SRC" "$SHIPS" "$HOLES"; fi
done
step "plate_test, checkers (build)" g++ "${FLAGS[@]}" -g -fsanitize=address,undefined -fno-sanitize-recover=all "$HERE/plate_test.cpp" "${PARTS[@]}" -lz -o "$OUT/plate_test_checked"
if [ -x "$OUT/plate_test_checked" ]; then step "plate_test, checkers" "$OUT/plate_test_checked" "$SRC" "$SHIPS" "$HOLES"; fi
step "fit (build)" g++ "${FLAGS[@]}" "$HERE/fit.cpp" "${PARTS[@]}" -lz -o "$OUT/fit"
step "ink_check" python3 -B "$HERE/../ship_grit/ink_check.py" "$OUT/ink"
if command -v glslangValidator >/dev/null; then step "chip_check" python3 -B "$HERE/chip_check.py" "$OUT/chip"; else echo "== chip_check: no glslangValidator here (apt-get install glslang-tools), left out"; fi
[ $STATUS -eq 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $STATUS
