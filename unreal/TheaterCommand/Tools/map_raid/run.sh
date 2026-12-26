#!/bin/bash
# A raid over the campaign map as a war film shows it (row trueraid, tc.Map.TrueRaid), its cloud test: how it is flown by
# itself (Campaign/MapRaid.h, plan_test.cpp), then the game's own raids over the game's own map (raid_test.cpp) and the guns
# round its towns that turn after them (row flakring, tc.Look.FlakRing; flak_test.cpp), compiled
# against the stand-ins of Tools/true_armies. Under a minute once built.
# Usage: Tools/map_raid/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TRUEARMIES_OUT:-${TMPDIR:-/tmp}/true_armies}"
. "$ROOT/Tools/true_armies/build.sh"
SRC="$ROOT/Source/TheaterCommand"

mkdir -p "$OUT/now/cut"
python3 "$HERE/cut.py" "$SRC" "$OUT/now/cut/raid_actor.cpp"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -I"$SRC" "$HERE/plan_test.cpp" -o "$OUT/now/plan_test"
GUNS=("$HERE/not_here.cpp" "$SRC/Campaign/CampaignRaidNight.cpp" "$SRC/Campaign/CampaignFlak.cpp" "$SRC/Campaign/CampaignBigWorks.cpp" "$SRC/Campaign/CampaignTrueSeats.cpp")
SOURCES=("$HERE/raid_test.cpp" "$OUT/now/cut/raid_actor.cpp" "$SRC/Campaign/CampaignRaids.cpp" "${GUNS[@]}")
build raid_test "$SRC" "$OUT/now"
SOURCES[0]="$HERE/flak_test.cpp"
build flak_test "$SRC" "$OUT/now"

FAILED=0
declare -A RUNS=([plan]="plan_test 400 0" [plan2]="plan_test 400 1" [europe]="raid_test -Raids=80 -Seed=1" [world]="raid_test -TheaterWorld -Raids=60 -Seed=2" [old]="raid_test -Raids=20 -Seed=3 -Old" [guns]="flak_test -Raids=40" [gunsworld]="flak_test -TheaterWorld -Raids=40 -Seed=2")
declare -A RUNNING=()
for NAME in "${!RUNS[@]}"; do
  # shellcheck disable=SC2086
  "$OUT/now/"${RUNS[$NAME]} > "$OUT/raid-$NAME.txt" 2> /dev/null &
  RUNNING[$NAME]=$!
done
for NAME in "${!RUNS[@]}"; do
  wait "${RUNNING[$NAME]}" || FAILED=1
  echo "$NAME (${RUNS[$NAME]}):"
  sed 's/^/  /' "$OUT/raid-$NAME.txt"
done
exit $FAILED
