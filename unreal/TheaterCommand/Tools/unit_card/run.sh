#!/bin/bash
# The unit cards' machines in the battles' worn paint, cloud test (Battle/UnitCard; release 2, the row "cardpaint").
# UNIT_CARD_PICTURES=<folder> draws each machine as her card's cameras see her (flat paint; the field, sky or sea as in the game).
# Usage: Tools/unit_card/run.sh [name ...]   (default: every vehicle with a worn skin and every aircraft with a painted hull)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${UNIT_CARD_OUT:-${TMPDIR:-/tmp}/unit_card}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -pthread -I$SRC -I$HERE"
FILES="$HERE/unit_card_test.cpp $HERE/card_ground_check.cpp"
for NAME in UnitCard CardGround LandKit LandArmourSkin LandGear LandJson Fates AirScrew; do FILES="$FILES $SRC/Battle/$NAME.cpp"; done
export FLAGS OUT CXX="${CXX:-g++}"
# (one compiler run a file, three at a time; clang only reads them, for the warnings the Mac's compiler gives)
if command -v clang++ >/dev/null 2>&1; then
  printf '%s\n' $FILES | xargs -P 3 -I{} sh -c 'clang++ $FLAGS -fsyntax-only {}'
fi
printf '%s\n' $FILES | xargs -P 3 -I{} sh -c '$CXX $FLAGS -c {} -o "$OUT/$(basename {} .cpp).o"'
$CXX -pthread "$OUT"/*.o -o "$OUT/unit_card_test"
"$OUT/unit_card_test" "$ROOT/Content" "$@"
