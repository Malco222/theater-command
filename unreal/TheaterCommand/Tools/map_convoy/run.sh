#!/bin/bash
# The convoys of the campaign map's sea lanes and the submarines that hunt them (row trueconvoys, tc.Map.TrueConvoys), their
# cloud test: 3,000 attacks by themselves (Campaign/MapConvoy.h, plan_test.cpp), then every stretch of every lane on the game's
# own maps with its ships laid, made, moved, attacked and drawn by the game's own code (Campaign/CampaignConvoys.cpp,
# convoy_test.cpp), compiled against the stand-ins of Tools/true_armies. The lanes are those of a Britain at war:
# lanes-europe.txt and lanes-world.txt, one a line: state, flow, then the places of its path as the rules give them.
# Under a minute once built; the whole-world runs take 4 to 5 GB of memory each, so they go one after the other.
# Usage: Tools/map_convoy/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TRUEARMIES_OUT:-${TMPDIR:-/tmp}/true_armies}"
. "$ROOT/Tools/true_armies/build.sh"
SRC="$ROOT/Source/TheaterCommand"
FIGHTS="$ROOT/Tools/map_fight"

mkdir -p "$OUT/now/cut"
python3 "$FIGHTS/cut.py" "$SRC" "$OUT/now/cut"
python3 "$ROOT/Tools/pieces_spread/cut.py" "$SRC" "$OUT/now/cut/spread_actor.cpp"
cp -u "$FIGHTS/not_here.cpp" "$OUT/now/cut/fight_not_here.cpp"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -I"$SRC" "$HERE/plan_test.cpp" -o "$OUT/now/convoy_plan"
SOURCES=("$HERE/convoy_test.cpp" "$OUT/now/cut/fight_not_here.cpp" "$OUT/now/cut/fight_sea.cpp" "$OUT/now/cut/spread_actor.cpp" "$SRC/Campaign/CampaignConvoys.cpp" "$SRC/Campaign/CampaignFights.cpp" "$SRC/Campaign/CampaignLandings.cpp"
  "$SRC/Campaign/CampaignSeaFights.cpp" "$SRC/Campaign/CampaignPiecesSpread.cpp" "$SRC/Campaign/CampaignTrueShipsMap.cpp")
build convoy_test "$SRC" "$OUT/now" -I"$FIGHTS"

FAILED=0
tell() { # <name>: how it ended, and its last lines
  if wait "$2"; then echo "$1:"; else echo "$1: FAULTS"; FAILED=1; grep -m 8 FAULT "$OUT/convoy-$1.txt" || true; fi
  tail -n "$3" "$OUT/convoy-$1.txt" | sed 's/^/  /'
}
run() { # <name> <words>
  local NAME="$1"; shift
  "$@" > "$OUT/convoy-$NAME.txt" 2>&1 &
}
TEST="$OUT/now/convoy_test"
run plan "$OUT/now/convoy_plan"; PLAN=$!
# -Strikes=1: attacks as in the game; else a convoy is called to wherever the eye is, and attacked at once
EUROPE=("-Strikes=1" "-Strikes=1 -Fleets -Eye=3200 -From=733" "-Strikes=1 -From=1911 -Eye=4700" "-Strikes=1 -Fleets -Eye=900 -From=5217.3" "-Eye=1650" "-Fleets -Eye=2900 -From=7829" "-Strikes=1 -From=11737 -Eye=3900" "-Strikes=1 -Fleets -Eye=7400 -From=40000")
for K in 0 3 6; do
  WAITS=()
  for N in 0 1 2; do
    [ $((K + N)) -lt ${#EUROPE[@]} ] || continue
    # shellcheck disable=SC2086
    run "europe$((K + N))" "$TEST" -Lanes="$HERE/lanes-europe.txt" ${EUROPE[$((K + N))]}; WAITS+=($!)
  done
  for N in "${!WAITS[@]}"; do tell "europe$((K + N))" "${WAITS[$N]}" 4; done
done
tell plan $PLAN 2
N=0
for WORDS in "-Strikes=1 -Fleets -From=3303.7" "-Strikes=1 -Eye=1100 -From=20011" "-Eye=4700"; do
  # shellcheck disable=SC2086
  run "world$N" "$TEST" -TheaterWorld -TheaterFar -Lanes="$HERE/lanes-world.txt" $WORDS
  tell "world$N" $! 4
  N=$((N + 1))
done
exit $FAILED
