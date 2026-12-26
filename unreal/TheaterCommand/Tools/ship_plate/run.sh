#!/bin/bash
# The ships' plating in the cloud (the row "shipplates"; Battle/ShipPlateInk.inl, Battle/ShipPlateCore.h) and the sea's light on
# them (the row "shipsealight"; Battle/ShipSeaInk.inl, Battle/ShipSeaCore.h). No Unreal and no graphics chip:
#   - plate_test: every finer ship's own points through the ink, near and far, with g++ and clang++ and once more with g++'s
#     address and undefined-behaviour checkers;
#   - sea_test: the same for the sea's light and the wet along their waterlines;
#   - fit: the program that prints the table's rows off the models, built;
#   - ink_check (Tools/ship_grit): the text that Tools/build_content.py gives the material, with the pins it wires, as C++;
#   - chip_check: the same text through a real shader compiler, where there is one (Ubuntu's glslang-tools), told if not.
# To look at it: Tools/ship_grit/look.cpp with "plates 1", and Tools/fleet_sea/look.cpp with "plates=1", in a sea,
# where "sealight=1" adds the sea's light ("seanow=" its seconds).
# Usage: Tools/ship_plate/run.sh     (SHIP_PLATE_OUT: where to build, /tmp/ship_plate by itself)
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
SHIPS="$ROOT/Content/Models/Ships/Fine"
HOLES="$ROOT/Content/Data/Battle/ship-openings.json"
OUT="${SHIP_PLATE_OUT:-${TMPDIR:-/tmp}/ship_plate}"
mkdir -p "$OUT"
step() {
  local NAME="$1"
  shift
  echo "== $NAME"
  if "$@"; then echo "== $NAME: passed"; else echo "== $NAME: FAILED"; STATUS=1; fi
}
PARTS=("$SRC/Battle/ShipOpenings.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
FLAGS=(-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror "-I$SRC" "-I$HERE")
CHECKERS=(-g -fsanitize=address,undefined -fno-sanitize-recover=all)
rm -f "$OUT"/plate_test* "$OUT"/sea_test* "$OUT/fit" "$OUT"/*.log
# (one of the two tests, built one way and run: its name, what the way is called, the compiler, more flags for it)
test_with() {
  local TEST="$1" WAY="$2" CXX="$3"
  shift 3
  step "$TEST, $WAY (build)" "$CXX" "${FLAGS[@]}" "$@" "$HERE/$TEST.cpp" "${PARTS[@]}" -lz -o "$OUT/${TEST}_$WAY"
  if [ -x "$OUT/${TEST}_$WAY" ]; then step "$TEST, $WAY" "$OUT/${TEST}_$WAY" "$SRC" "$SHIPS" "$HOLES"; fi
}
rest() {
  step "fit (build)" g++ "${FLAGS[@]}" "$HERE/fit.cpp" "${PARTS[@]}" -lz -o "$OUT/fit"
  step "ink_check" python3 -B "$HERE/../ship_grit/ink_check.py" "$OUT/ink"
  if command -v glslangValidator >/dev/null; then step "chip_check" python3 -B "$HERE/chip_check.py" "$OUT/chip"; else echo "== chip_check: no glslangValidator here (apt-get install glslang-tools), left out"; fi
}
# (four lanes side by side, each with a log of its own, shown one after another once all are through)
( STATUS=0; for TEST in plate_test sea_test; do test_with $TEST g++ g++; done; exit $STATUS ) >"$OUT/1.log" 2>&1 & A=$!
( STATUS=0; for TEST in plate_test sea_test; do test_with $TEST clang++ clang++; done; exit $STATUS ) >"$OUT/2.log" 2>&1 & B=$!
( STATUS=0; for TEST in plate_test sea_test; do test_with $TEST checkers g++ "${CHECKERS[@]}"; done; exit $STATUS ) >"$OUT/3.log" 2>&1 & C=$!
( STATUS=0; rest; exit $STATUS ) >"$OUT/4.log" 2>&1 & D=$!
BAD=0
for LANE in $A $B $C $D; do wait "$LANE" || BAD=1; done
cat "$OUT"/[1-4].log
[ $BAD -eq 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $BAD
