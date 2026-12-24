#!/bin/bash
# The campaign map's fourth look (release 2: tc.Map.TrueWoods, TrueFields, TrueRivers, TrueSmoke), its cloud test: builds the
# game's own code with no engine, on the stand-ins of shim/, with the warnings the Mac turns into errors, and runs it.
# Usage: Tools/true_land/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${TRUELAND_OUT:-${TMPDIR:-/tmp}/true_land}"
mkdir -p "$OUT"
python3 "$HERE/cut.py" "$SRC/Campaign/CampaignMapActor.h" "$SRC/Campaign/CampaignMapActor.cpp" "$OUT"
# (the sums that need no engine at all, by themselves and at their strictest)
for SUMS in MapWoods MapFields MapRivers MapSmoke MapCrowns; do
  echo "#include \"Campaign/$SUMS.h\"" > "$OUT/$SUMS.cpp"
  ${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wshadow -Wfloat-conversion -Werror -I"$SRC" -c "$OUT/$SUMS.cpp" -o "$OUT/$SUMS.o"
done
${CXX:-g++} -std=c++20 -O2 -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/shim" -I"$OUT" "$HERE/land_test.cpp" "$SRC/Campaign/CampaignTrueLand.cpp" "$SRC/Campaign/CampaignTrueWoods.cpp" -idirafter "$SRC" -pthread -o "$OUT/land_test"
python3 - "$HERE/../../../../src/generated/campaign-rivers.json" "$OUT/rivers.txt" <<'COURSES'
import json, sys
great = "Rhine Danube Vistula Dnieper Volga Don Elbe Oder Loire Seine Rhone Po Nile Dvina Niemen Bug Dniester".split()
with open(sys.argv[2], "w") as out:
    for river in json.load(open(sys.argv[1]))["rivers"]:
        points = river["pts"]
        if len(points) > 1:
            print(0.625 if river["name"] in great else 0.425, len(points), *(value for point in points for value in point), file=out)
COURSES
"$OUT/land_test" "$OUT/rivers.txt"
