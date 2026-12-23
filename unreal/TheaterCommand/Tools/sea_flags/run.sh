#!/bin/bash
# The ships' flags (sea_flags_test.cpp says what it holds): built with g++ and clang++, and with g++'s address and
# undefined-behaviour checkers. Usage: Tools/sea_flags/run.sh [a file for the cloths of a picture]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SEA_FLAGS_OUT:-${TMPDIR:-/tmp}/sea_flags}"
mkdir -p "$OUT"
FILES=("$HERE/sea_flags_test.cpp" "$SRC/Battle/SeaFlags.cpp" "$SRC/Battle/ShipDecks.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
for CXX in g++ clang++; do
  echo "== sea_flags_test, $CXX"
  $CXX -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror -I"$SRC" "${FILES[@]}" -lz -o "$OUT/sea_flags_test_$CXX"
  "$OUT/sea_flags_test_$CXX" "$ROOT/Content/Models/Ships" "$SRC" "$@" | tail -n "${SEA_FLAGS_LINES:-60}"
done
echo "== sea_flags_test, g++ with the address checker"
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wshadow -Werror -I"$SRC" "${FILES[@]}" -lz -o "$OUT/sea_flags_test_checked"
"$OUT/sea_flags_test_checked" "$ROOT/Content/Models/Ships" "$SRC" | tail -n 2
