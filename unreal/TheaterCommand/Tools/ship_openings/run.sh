#!/bin/bash
# Where smoke can come out of a ship (ship_openings_test.cpp says what it holds): built with g++ and clang++, and with g++'s
# address and undefined-behaviour checkers, over the game's own table and every ship's model. Usage: Tools/ship_openings/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_OPENINGS_OUT:-${TMPDIR:-/tmp}/ship_openings}"
mkdir -p "$OUT"
FILES=("$HERE/ship_openings_test.cpp" "$SRC/Battle/ShipOpenings.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
One() {
  local NAME="$1"
  shift
  "$@" -std=c++20 -ffp-contract=off -Wall -Wextra -Wshadow -Werror -I"$SRC" "${FILES[@]}" -lz -o "$OUT/test_$NAME" && "$OUT/test_$NAME" "$ROOT" > "$OUT/$NAME.txt"
}
One g++ g++ -O2 &
JOBS=($!)
One clang++ clang++ -O2 &
JOBS+=($!)
One checked g++ -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all &
JOBS+=($!)
BAD=0
K=0
for NAME in g++ clang++ checked; do
  DONE=0
  wait "${JOBS[$K]}" || DONE=$?
  K=$((K + 1))
  echo "== ship_openings_test, $NAME"
  if [ "$DONE" -eq 0 ]; then tail -n "${SHIP_OPENINGS_LINES:-40}" "$OUT/$NAME.txt"; else echo "FAILED"; tail -n 40 "$OUT/$NAME.txt" || true; BAD=1; fi
done
exit "$BAD"
