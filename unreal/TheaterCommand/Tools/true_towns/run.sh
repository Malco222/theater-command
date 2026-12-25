#!/bin/bash
# The campaign map's towns (release 2: tc.Map.TrueTowns), their cloud test: builds the game's own Township and Civic with no
# engine, with the warnings the Mac turns into errors, and runs them over every manner of town.
# Usage: Tools/true_towns/run.sh [a commit]
# With a commit it also builds the towns as they were there, and says whether they are the same to the last point with the
# switch off. (Before the painted towns: 8f722621c.)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${TRUETOWNS_OUT:-${TMPDIR:-/tmp}/true_towns}"
mkdir -p "$OUT/now" "$OUT/was"
python3 "$HERE/cut.py" "$SRC/Campaign/CampaignMiniatures.h" "$SRC/Campaign/CampaignMiniatures.cpp" "$OUT/now"
${CXX:-g++} -std=c++20 -O1 -DPAINTED -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/../true_land/shim" -I"$OUT/now" "$HERE/town_test.cpp" -idirafter "$SRC" -pthread -o "$OUT/town_test" &
NOW=$!
if [ $# -gt 0 ]; then
  for FILE in CampaignMiniatures.h CampaignMiniatureParts.h CampaignMiniatures.cpp; do git -C "$SRC" show "$1:./Campaign/$FILE" > "$OUT/was/$FILE"; done
  python3 "$HERE/cut.py" "$OUT/was/CampaignMiniatures.h" "$OUT/was/CampaignMiniatures.cpp" "$OUT/was"
  ${CXX:-g++} -std=c++20 -O1 -w -I"$HERE/../true_land/shim" -I"$OUT/was" "$HERE/town_test.cpp" -idirafter "$SRC" -pthread -o "$OUT/town_was"
fi
wait $NOW
if [ $# -gt 0 ]; then
  "$OUT/town_was" "$OUT/was.txt"
  "$OUT/town_test" "$OUT/now.txt"
  cmp "$OUT/was.txt" "$OUT/now.txt"
  echo "with the switch off every town is the same as at $1, to the last point ($(wc -l < "$OUT/now.txt") lines)"
fi
"$OUT/town_test"
