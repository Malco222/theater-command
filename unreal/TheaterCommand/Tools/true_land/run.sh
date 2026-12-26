#!/bin/bash
# The campaign map's fourth look (release 2: tc.Map.TrueWoods, TrueFields, TrueRivers, TrueSmoke), its cloud test: builds the
# game's own code with no engine, on the stand-ins of shim/, with the warnings the Mac turns into errors, and runs it.
# Usage: Tools/true_land/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${TRUELAND_OUT:-${TMPDIR:-/tmp}/true_land}"
mkdir -p "$OUT"
python3 "$HERE/cut.py" "$SRC/Campaign/CampaignMapActor.h" "$SRC/Campaign/CampaignMapActor.cpp" "$SRC/Campaign/CampaignTrueSeats.cpp" "$OUT"
# (the sums that need no engine at all, by themselves and at their strictest)
for SUMS in MapWoods MapFields MapRivers MapSmoke MapCrowns MapBridges MapTowns; do
  echo "#include \"Campaign/$SUMS.h\"" > "$OUT/$SUMS.cpp"
  ${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Wshadow -Wfloat-conversion -Werror -I"$SRC" -c "$OUT/$SUMS.cpp" -o "$OUT/$SUMS.o"
done
${CXX:-g++} -std=c++20 -O2 -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I"$HERE/shim" -I"$OUT" "$HERE/land_test.cpp" "$SRC/Campaign/CampaignTrueLand.cpp" "$SRC/Campaign/CampaignTrueWoods.cpp" "$SRC/Campaign/CampaignBridges.cpp" -idirafter "$SRC" -pthread -o "$OUT/land_test"
python3 - "$HERE/../../../../src/generated" "$OUT" <<'COURSES'
import json, sys
great = "Rhine Danube Vistula Dnieper Volga Don Elbe Oder Loire Seine Rhone Po Nile Dvina Niemen Bug Dniester".split()
of = lambda name: json.load(open(f"{sys.argv[1]}/{name}.json"))
rivers = of("campaign-rivers")
with open(sys.argv[2] + "/rivers.txt", "w") as out:
    for river in rivers["rivers"]:
        points = river["pts"]
        print(0.625 if river["name"] in great else 0.425, len(points), *(value for point in points for value in point), file=out)
with open(sys.argv[2] + "/net.txt", "w") as out:
    for town in of("campaign-map")["regions"]:
        # (how far its roofs reach: FirstTownRadius and TownSpread, but for the towns that have less room)
        flags = town.get("flags", {})
        capital, city, big = flags.get("cap"), town["terrain"] == "urban", town.get("vp", 0) >= 2 or town.get("fac", 0) >= 2
        some = town.get("vp", 0) > 0 or town.get("fac", 0) > 0 or flags.get("oil") or flags.get("port")
        print("town", town["id"], town["x"], town["y"], 17.7 if capital else 11.9 if city else 8.0 if big else 5.3 if some else 3.0, file=out)
        for poly in town["polys"]:
            print("province", town["id"], len(poly[0]), 0, 0, *(value for point in poly[0] for value in point), file=out)
    for link in of("campaign-rails")["links"]:
        print("rail", *link[:4], file=out)
    for crossing in rivers["crossings"]:
        print("crossing", *crossing[:5], file=out)
COURSES
"$OUT/land_test" "$OUT/rivers.txt" "$OUT/net.txt"
