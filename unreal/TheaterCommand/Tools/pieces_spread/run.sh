#!/bin/bash
# The campaign map's armies and fleets made again when they can be seen (tc.Speed.PiecesSpread), and fleets that keep the ships
# that stand there (tc.Speed.KeepShips), their cloud test: the game's own laying of a war (ShowArmies, ShowFleets) and its own
# pieces, compiled against the stand-ins of Tools/true_armies, through months of an invented war on two tables, one the old way
# and one the new, with an eye that goes about over both.
# Usage: Tools/pieces_spread/run.sh [a commit]
# With a commit it also builds the laying and the pieces as they were there, and says whether they are the same to the last
# point with the switch off. (Before both switches: e9691d121.)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TRUEARMIES_OUT:-${TMPDIR:-/tmp}/true_armies}"
. "$ROOT/Tools/true_armies/build.sh"

spread() { # <folder of Source/TheaterCommand> <out folder> <flags>
  mkdir -p "$2/cut"
  python3 "$HERE/cut.py" "$1" "$2/cut/spread_actor.cpp"
  SOURCES=("$HERE/spread_test.cpp" "$2/cut/spread_actor.cpp")
  if [ -f "$1/Campaign/CampaignPiecesSpread.cpp" ]; then SOURCES+=("$1/Campaign/CampaignPiecesSpread.cpp"); fi
  if [ -f "$1/Campaign/CampaignTrueShipsMap.cpp" ]; then SOURCES+=("$1/Campaign/CampaignTrueShipsMap.cpp"); fi
  if [ -f "$1/Campaign/CampaignSeaFights.cpp" ]; then # (no battle at sea is seen here: Tools/map_fight tests those)
    printf '%s\n' '#include "Campaign/CampaignMapActor.h"' 'bool ACampaignMapActor::IsInSeaFight(int32) const { return false; }' 'void ACampaignMapActor::KeepSeaFleets() {}' > "$2/cut/no_sea_fight.cpp"
    SOURCES+=("$2/cut/no_sea_fight.cpp")
  fi
  build spread_test "$@"
}

spread "$ROOT/Source/TheaterCommand" "$OUT/now" -DSPREAD

FAILED=0
# (-Keep: with tc.Speed.KeepShips on the second table too. ships and fleets: that switch alone and many fleets, caught in the
# middle of their ways too, in ships with each ship riding in a mesh of her own.)
declare -A RUNS=([europe]="-Seed=1 -Keep -TheaterShipRide -TheaterShipWay" [field]="-TheaterTrueArmies -Seed=2 -Keep -TheaterShipWay" [world]="-TheaterWorld -Months=8 -Seed=3 -Keep -TheaterShipWay"
  [slow]="-Share=0.2 -Frames=40 -Seed=4" [ships]="-Share=0 -Keep -Fleets=60 -Frames=30 -Months=14 -TheaterShipRide -TheaterShipWay -Seed=5"
  [fleets]="-Share=0 -Keep -Fleets=60 -Frames=30 -Months=14 -TheaterShipWay -Seed=6")
declare -A RUNNING=()
for NAME in "${!RUNS[@]}"; do
  # shellcheck disable=SC2086
  "$OUT/now/spread_test" ${RUNS[$NAME]} > "$OUT/spread-$NAME.txt" 2> /dev/null &
  RUNNING[$NAME]=$!
done
for NAME in "${!RUNS[@]}"; do
  wait "${RUNNING[$NAME]}" || FAILED=1
  echo "$NAME (${RUNS[$NAME]}):"
  sed 's/^/  /' "$OUT/spread-$NAME.txt"
done

if [ $# -gt 0 ]; then
  OLDER="$(older "$1")"
  spread "$OLDER/Source/TheaterCommand" "$OLDER/was"
  "$OLDER/was/spread_test" -Sums -TheaterShipWay > "$OUT/was.txt" 2> /dev/null &
  WAS=$!
  "$OUT/now/spread_test" -Sums -TheaterShipWay > "$OUT/off.txt" 2> /dev/null
  wait $WAS
  tail -n 1 "$OUT/off.txt"
  cmp "$OUT/was.txt" "$OUT/off.txt"
  echo "with the switch off every piece is the same as at $1, to the last point"
fi
exit $FAILED
