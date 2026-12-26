#!/bin/bash
# Where the provinces' names lie on the campaign map, and how a letter goes round the flags in front of it (release 2,
# tc.Map.NamesUnder), their cloud test: Campaign/MapLetters.h, and the provinces' part of BuildWords and ArmySpot cut out of the
# game's own CampaignMapActor.cpp, over every province of Europe's map and of the whole world's, with an airfield in every
# province and a shipyard in every port. Counted with the switch off and on: names under an army, under a work, on each other. And
# from high up, the flags that fly over another province than their army (tc.Map.FlagsHome, Campaign/MapStandard.h).
# All of it a second time with the armies in the field (tc.Map.TrueArmies), which stand at other places.
# Usage: Tools/map_names/run.sh [-tell]   (-tell: a line for every name an army still covers)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
DATA="$ROOT/../../src/generated"
OUT="${NAMES_OUT:-${TMPDIR:-/tmp}/map_names}"
mkdir -p "$OUT"
python3 "$HERE/cut.py" "$SRC/Campaign/CampaignMapActor.h" "$SRC/Campaign/CampaignMapActor.cpp" "$SRC/Campaign/CampaignTrueArmies.cpp" "$OUT"
SHIM=(-std=c++20 -O2 -DTRUE_SEATS -DMAP_NAMES -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/../big_works/shim" -I"$OUT" -idirafter "$SRC")
${CXX:-g++} "${SHIM[@]}" -c "$SRC/Campaign/CampaignTrueSeats.cpp" -o "$OUT/seats.o" &
SEATS=$!
${CXX:-g++} "${SHIM[@]}" -c "$SRC/Campaign/CampaignBigWorks.cpp" -o "$OUT/works.o" &
WORKS=$!
${CXX:-g++} "${SHIM[@]}" -c "$HERE/names_test.cpp" -o "$OUT/names.o"
wait $SEATS; wait $WORKS
${CXX:-g++} "$OUT/names.o" "$OUT/seats.o" "$OUT/works.o" -o "$OUT/names_test"
for NAME in campaign-map world-whole; do
  python3 "$HERE/places.py" "$DATA/$NAME.json" "$OUT/$NAME.txt"
  "$OUT/names_test" "$OUT/$NAME.txt" "$@"
  TRUE_ARMIES=1 "$OUT/names_test" "$OUT/$NAME.txt" "$@"
done
