#!/bin/bash
# Where the great works stand on the campaign map (release 2, tc.Map.BigWorks), their cloud test: builds
# Campaign/BigWorks.h (the game's own code, no engine) with the strictest warnings and checks it over every town with a
# factory, on Europe's map and on the whole world's. No works stand in the sea or on their own town's roofs; the halls of
# a yard never touch; nearly none stands where the town's first army does or across a river.
# Usage: Tools/big_works/run.sh [-tell]   (-tell: a line for every town)
# A picture's model of one town: $OUT/works_draw $OUT/campaign-map.txt Berlin berlin.json [how many are wrecked]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
DATA="$ROOT/../../src/generated"
OUT="${BIGWORKS_OUT:-${TMPDIR:-/tmp}/big_works}"
mkdir -p "$OUT"
${CXX:-g++} -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror -I"$SRC" "$HERE/big_works_test.cpp" -o "$OUT/big_works_test"
"$OUT/big_works_test"
# The halls themselves: Campaign/CampaignBigWorks.cpp as it is, on the engine's stand-ins of shim/ and with its own part of
# the table's header, so that a name or a type that does not agree is found here and not on the Mac.
python3 - "$SRC/Campaign/CampaignMapActor.h" "$OUT/big_works_members.inc" <<'CUT'
import sys
text = open(sys.argv[1]).read()
start = text.index("\t// ---- (release 2, the great works:")
open(sys.argv[2], "w").write(text[start:text.index("\t// ---- (end release 2)", start)])
CUT
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/shim" -I"$OUT" "$HERE/works_draw.cpp" "$SRC/Campaign/CampaignBigWorks.cpp" -idirafter "$SRC" -o "$OUT/works_draw"
for MAP in "campaign-map campaign-rails campaign-rivers" "world-whole world-whole-rails world-whole-rivers"; do
  set -- $MAP "$@"
  python3 "$HERE/towns.py" "$DATA/$1.json" "$DATA/$2.json" "$DATA/$3.json" "$OUT/$1.txt"
  echo "$1:"
  NAME="$1"
  shift 3
  "$OUT/big_works_test" "$@" "$OUT/$NAME.txt"
  "$OUT/works_draw" "$OUT/$NAME.txt"
done
