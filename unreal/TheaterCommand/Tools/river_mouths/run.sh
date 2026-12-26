#!/bin/bash
# Where the campaign map's rivers end (release 2, tc.Map.RiverMouths), their cloud test: Campaign/MapRiverMouths.h and
# Campaign/CampaignRiverMouths.cpp, the game's own files, over every river of Europe's map and of the whole world's. None
# may stop on dry land, unless it sinks into it, and none is moved above its last leg.
# Usage: Tools/river_mouths/run.sh   (the courses before and after: $MOUTHS_OUT/<map>-courses.txt)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
DATA="$ROOT/../../src/generated"
OUT="${MOUTHS_OUT:-${TMPDIR:-/tmp}/river_mouths}"
mkdir -p "$OUT"
SHIM=(-std=c++20 -O2 -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/shim" -I"$HERE/../big_works/shim" -idirafter "$SRC")
${CXX:-g++} "${SHIM[@]}" -c "$SRC/Campaign/CampaignRiverMouths.cpp" -o "$OUT/mouths.o" &
MOUTHS=$!
${CXX:-g++} "${SHIM[@]}" -c "$HERE/mouths_test.cpp" -o "$OUT/test.o"
wait $MOUTHS
${CXX:-g++} "$OUT/test.o" "$OUT/mouths.o" -o "$OUT/mouths_test"
EUROPE=("$DATA/campaign-map.json" "$DATA/campaign-rivers.json" "$DATA/campaign-rails.json")
WORLD=("$DATA/world-whole.json" "$DATA/world-whole-rivers.json" "$DATA/world-whole-rails.json")
python3 "$HERE/rivers.py" "$OUT/europe.txt" "${EUROPE[@]}"
python3 "$HERE/rivers.py" "$OUT/world.txt" "${WORLD[@]}" "${EUROPE[@]}"
echo "Europe:"
"$OUT/mouths_test" "$OUT/europe.txt" 0 "$OUT/europe-courses.txt"
echo "the whole world:"
"$OUT/mouths_test" "$OUT/world.txt" 1 "$OUT/world-courses.txt"
