#!/bin/bash
# The finer ships' cloud test (fine_core_test.cpp says what it holds): built with g++ and with clang++, and once more with
# g++'s address and undefined-behaviour checkers, for the broken files.
# Usage: Tools/ship_fine/run.sh   (SHIP_FINE_OUT names the build folder; SHIP_FINE_COMPILERS="g++ clang++" by default)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_FINE_OUT:-${TMPDIR:-/tmp}/ship_fine}"
mkdir -p "$OUT"
FILES=("$HERE/fine_core_test.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
for CXX in ${SHIP_FINE_COMPILERS:-g++ clang++}; do
  NAME="$(basename "$CXX")"
  echo "== fine_core_test, $NAME"
  $CXX -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror -I"$SRC" "${FILES[@]}" -lz -o "$OUT/fine_core_test_$NAME"
  "$OUT/fine_core_test_$NAME" "$SRC" "$ROOT/Content/Models/Ships/Fine"
done
if [ "${SHIP_FINE_CHECKERS:-1}" = 1 ]; then
  echo "== fine_core_test, g++ with the address checker"
  g++ -std=c++20 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wshadow -Werror -I"$SRC" "${FILES[@]}" -lz -o "$OUT/fine_core_test_checked"
  "$OUT/fine_core_test_checked" "$SRC" "$ROOT/Content/Models/Ships/Fine"
fi
