#!/bin/bash
# Where the shipyards and the airfields stand on the campaign map, and what they look like (release 2, tc.Map.TrueSeats),
# their cloud test: Campaign/MapSeats.h and Campaign/CampaignTrueSeats.cpp, the game's own files, over every province of
# Europe's map and of the whole world's. None over water or on the shipyard beside it, none in a hill; no face from behind.
# Usage: Tools/true_seats/run.sh [-tell]   (-tell: a line for every place)
# SEATS_HEIGHTS=<folder with size.txt and height.f32>: Europe over the table's own ground as it is drawn.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
DATA="$ROOT/../../src/generated"
OUT="${SEATS_OUT:-${TMPDIR:-/tmp}/true_seats}"
mkdir -p "$OUT"
python3 - "$SRC/Campaign/CampaignMapActor.h" "$OUT" <<'CUT'
import sys
text = open(sys.argv[1]).read()
for name, first in (("big_works", "\t// ---- (release 2, the great works:"), ("true_seats", "\t// ---- (release 2, the true seats:")):
    start = text.index(first)
    open(f"{sys.argv[2]}/{name}_members.inc", "w").write(text[start:text.index("\t// ---- (end release 2)", start)])
CUT
${CXX:-g++} -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror -I"$SRC" "$HERE/seats_test.cpp" -o "$OUT/seats_test" &
RULE=$!
SHIM=(-std=c++20 -O2 -DTRUE_SEATS -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/../big_works/shim" -I"$OUT" -idirafter "$SRC")
${CXX:-g++} "${SHIM[@]}" -c "$SRC/Campaign/CampaignTrueSeats.cpp" -o "$OUT/seats.o" &
SEATS=$!
${CXX:-g++} "${SHIM[@]}" -c "$SRC/Campaign/CampaignBigWorks.cpp" -o "$OUT/works.o" &
WORKS=$!
${CXX:-g++} "${SHIM[@]}" -c "$HERE/seats_draw.cpp" -o "$OUT/draw.o"
wait $RULE; wait $SEATS; wait $WORKS
${CXX:-g++} "$OUT/draw.o" "$OUT/seats.o" "$OUT/works.o" -o "$OUT/seats_draw"
"$OUT/seats_test"
for MAP in "campaign-map campaign-rails campaign-rivers" "world-whole world-whole-rails world-whole-rivers"; do
  read -r NAME RAILS RIVERS <<< "$MAP"
  python3 "$HERE/towns.py" "$DATA/$NAME.json" "$DATA/$RAILS.json" "$DATA/$RIVERS.json" "$OUT/$NAME.txt"
  echo "$NAME:"
  HEIGHTS=""
  if [ "$NAME" = campaign-map ]; then HEIGHTS="${SEATS_HEIGHTS:-}"; fi
  "$OUT/seats_test" "$@" "$OUT/$NAME.txt" $HEIGHTS
  "$OUT/seats_draw" "$OUT/$NAME.txt" $HEIGHTS
done
