#!/bin/bash
# A raid between two small countries for the Mac's pictures of the row "ownmachines": a recorded raid (Tools/air_show/data/
# he111-1940.json, never shipped) with its aircraft renamed to the plain ones the rules send for such countries. The
# file it writes stands beside this script and is not kept: delete it after the run.
# Usage: Tools/unit_card/scenes/small-raid.sh [raiders, GRE] [defenders, FIN]
# Then the game with -TheaterAirBattle=../../../Tools/unit_card/scenes/small-raid (the key is read under Content/Data/AirBattles).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
FROM="${1:-GRE}"
TO="${2:-FIN}"
sed -e "s/\"model\":\"He111\"/\"model\":\"Bomber:$FROM\"/g" -e "s/\"model\":\"Bf109\"/\"model\":\"Fighter:$FROM\"/g" -e "s/\"model\":\"Spitfire\"/\"model\":\"Fighter:$TO\"/g" \
  -e "s/\"nat\":\"GER\"/\"nat\":\"$FROM\"/g" -e "s/\"nat\":\"UK\"/\"nat\":\"$TO\"/g" -e 's/"year":1940/"year":1941/g' \
  "$HERE/../../air_show/data/he111-1940.json" > "$HERE/small-raid.json"
grep -q "\"model\":\"Bomber:$FROM\"" "$HERE/small-raid.json" && echo "$HERE/small-raid.json: $FROM over $TO"
