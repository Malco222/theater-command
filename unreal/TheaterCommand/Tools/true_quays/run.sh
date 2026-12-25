#!/bin/bash
# Where the campaign map's quays lie (release 2, tc.Map.TrueQuays), their cloud test: Campaign/MapQuays.h and
# Campaign/CampaignQuays.cpp, the game's own files, over every port of Europe's map and of the whole world's. No ship may lie
# on the beach, and a quay that stood right may not move.
# Usage: Tools/true_quays/run.sh [-tell]   (-tell: a line for every quay that is laid anew)
# QUAYS_HEIGHTS=<folder with size.txt and height.f32>: Europe over the table's own ground as it is drawn.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
DATA="$ROOT/../../src/generated"
OUT="${QUAYS_OUT:-${TMPDIR:-/tmp}/true_quays}"
mkdir -p "$OUT"
SHIM=(-std=c++20 -O2 -DTRUE_QUAYS -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/../river_mouths/shim" -I"$HERE/../big_works/shim" -idirafter "$SRC")
for FILE in "$SRC/Campaign/CampaignQuays.cpp" "$SRC/Campaign/CampaignRiverMouths.cpp" "$HERE/quays_test.cpp"; do
  ${CXX:-g++} "${SHIM[@]}" -c "$FILE" -o "$OUT/$(basename "$FILE" .cpp).o" &
done
wait
${CXX:-g++} "$OUT/CampaignQuays.o" "$OUT/CampaignRiverMouths.o" "$OUT/quays_test.o" -o "$OUT/quays_test"
for MAP in "campaign-map campaign-rails campaign-rivers 0" "world-whole world-whole-rails world-whole-rivers 1"; do
  read -r NAME RAILS RIVERS WORLD <<< "$MAP"
  python3 "$HERE/../true_seats/towns.py" "$DATA/$NAME.json" "$DATA/$RAILS.json" "$DATA/$RIVERS.json" "$OUT/$NAME.txt"
  python3 -c '
import json, sys
for poly in json.load(open(sys.argv[1]))["land"]:
    ring = poly[0] if isinstance(poly[0][0], list) else poly
    print("C " + " ".join(f"{p[0]} {p[1]}" for p in ring))
' "$DATA/$NAME.json" >> "$OUT/$NAME.txt"
  echo "$NAME:"
  if [ "$WORLD" = 0 ] && [ -n "${QUAYS_HEIGHTS:-}" ]; then
    "$OUT/quays_test" "$OUT/$NAME.txt" "$WORLD" "$@" "$QUAYS_HEIGHTS"
  else
    "$OUT/quays_test" "$OUT/$NAME.txt" "$WORLD" "$@"
  fi
done
