#!/bin/bash
# Where smoke can come out of a ship (ship_openings_test.cpp says what it holds) and how the game's hits send it there
# (ship_looks_test.cpp, over Battle/ShipLooks.cpp itself and the stand-ins for the engine in shim/): built with g++ and clang++,
# and with g++'s address and undefined-behaviour checkers, over the game's own table and the ships' models; and whether the
# searchlights of Battle/ShipLamps.h stand where the models have them.
# Usage: Tools/ship_openings/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_OPENINGS_OUT:-${TMPDIR:-/tmp}/ship_openings}"
mkdir -p "$OUT"
PARTS=("$SRC/Battle/ShipOpenings.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
LOOKS=("$SRC/Battle/ShipLooks.cpp" "$SRC/Battle/ShipDecks.cpp" "$SRC/Battle/Fates.cpp" "$SRC/Battle/ConvoyLooksCore.cpp")
One() {
  local NAME="$1"
  shift
  "$@" -std=c++20 -ffp-contract=off -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/ship_openings_test.cpp" "${PARTS[@]}" -lz -o "$OUT/openings_$NAME" && "$OUT/openings_$NAME" "$ROOT" > "$OUT/openings_$NAME.txt"
}
Hit() {
  local NAME="$1"
  shift
  "$@" -std=c++20 -ffp-contract=off -Wall -Wextra -Wshadow -Werror -I"$HERE/shim" -I"$SRC" "$HERE/ship_looks_test.cpp" "${LOOKS[@]}" "${PARTS[@]}" -lz -o "$OUT/looks_$NAME" && "$OUT/looks_$NAME" "$ROOT" > "$OUT/looks_$NAME.txt"
}
JOBS=()
Start() {
  "$@" &
  JOBS+=($!)
}
for WHAT in One Hit; do
  Start "$WHAT" g++ g++ -O2
  Start "$WHAT" clang++ clang++ -O2
  Start "$WHAT" checked g++ -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
done
NAMES=(openings_g++ openings_clang++ openings_checked looks_g++ looks_clang++ looks_checked)
BAD=0
echo "== find_lamps: the searchlights of Battle/ShipLamps.h"
python3 -B "$HERE/find_lamps.py" --check || BAD=1
for K in "${!NAMES[@]}"; do
  DONE=0
  wait "${JOBS[$K]}" || DONE=$?
  echo "== ship_${NAMES[$K]}"
  if [ "$DONE" -eq 0 ]; then tail -n "${SHIP_OPENINGS_LINES:-40}" "$OUT/${NAMES[$K]}.txt"; else echo "FAILED"; tail -n 40 "$OUT/${NAMES[$K]}.txt" || true; BAD=1; fi
done
exit "$BAD"
