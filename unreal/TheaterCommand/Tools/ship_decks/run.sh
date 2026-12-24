#!/bin/bash
# The ships' decks (ship_decks_test.cpp says what it holds): built with g++ and clang++, and with g++'s address and
# undefined-behaviour checkers. Usage: Tools/ship_decks/run.sh [a folder for side pictures]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_DECKS_OUT:-${TMPDIR:-/tmp}/ship_decks}"
mkdir -p "$OUT"
FILES=("$HERE/ship_decks_test.cpp" "$SRC/Battle/ShipDecks.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp")
for CXX in g++ clang++; do
  echo "== ship_decks_test, $CXX"
  $CXX -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror -I"$SRC" "${FILES[@]}" -lz -o "$OUT/ship_decks_test_$CXX"
  "$OUT/ship_decks_test_$CXX" "$ROOT/Content/Models/Ships" "$@" | tail -n "${SHIP_DECKS_LINES:-60}"
done
echo "== ship_decks_test, g++ with the address checker"
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wshadow -Werror -I"$SRC" "${FILES[@]}" -lz -o "$OUT/ship_decks_test_checked"
"$OUT/ship_decks_test_checked" "$ROOT/Content/Models/Ships" | tail -n 2
