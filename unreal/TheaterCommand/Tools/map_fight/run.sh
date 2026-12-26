#!/bin/bash
# An attack on the campaign map as a war film shows it (row truefight, tc.Map.TrueFight), its cloud test: the battle by
# itself (Campaign/MapFight.h, plan_test.cpp), then attacks all over the game's own maps staged, moved and drawn by the
# game's own code (Campaign/CampaignFights.cpp, fight_test.cpp), and how the player's hands hold a result back until it is
# decided or a key is pressed (CampaignPlayerController.cpp, hold_test.cpp), compiled against the stand-ins of Tools/true_armies.
# And the landings he sends in (tc.Map.TrueFightLanding): the boats and the beach by themselves (Campaign/MapLanding.h,
# land_plan_test.cpp), and one on every coast of Europe and every second of the world's (Campaign/CampaignLandings.cpp, land_test.cpp).
# And the battles at sea (tc.Map.TrueFightSea): the two lines by themselves (Campaign/MapSeaFight.h, sea_plan_test.cpp), and one on
# every sea and in every harbour of Europe and a third of the world's (Campaign/CampaignSeaFights.cpp, sea_test.cpp).
# Then whole wars, played by the game's own rules with the player idle (months.ts), whose months are watched as he would watch
# them: the worst attack on him in each is seen being fought (tc.Map.TrueFightMonth, month_test.cpp). -Blind: by those he has
# not seen coming; -Dim: by a flag seen from afar. Norway, Denmark and America see those come who land on them from the sea.
# Under a minute once built; the wars are written once and again only when the rules change (about two minutes).
# Usage: Tools/map_fight/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TRUEARMIES_OUT:-${TMPDIR:-/tmp}/true_armies}"
. "$ROOT/Tools/true_armies/build.sh"
SRC="$ROOT/Source/TheaterCommand"

mkdir -p "$OUT/now/cut" "$OUT/wars"
# <nation>-<months>, with -far for the whole world
WARS=(FRA-10 POL-3 SOV-34 GER-66 UK-24 CHN-16-far NOR-14 DEN-9 USA-36-far)
"$ROOT/../../node_modules/.bin/esbuild" "$HERE/months.ts" --bundle --platform=node --format=esm --outfile="$OUT/wars/months.mjs" --log-level=warning
RULES="$(cksum < "$OUT/wars/months.mjs" | tr ' ' '-')"
WRITERS=()
for WAR in "${WARS[@]}"; do
  IFS=- read -r NATION MONTHS FAR <<< "$WAR"
  [ -f "$OUT/wars/$WAR-$RULES.txt" ] && continue
  (TC_FAR=$([ -n "$FAR" ] && echo 1 || echo 0) node "$OUT/wars/months.mjs" "$NATION" "$MONTHS" 5 "$OUT/wars/$WAR.part" > /dev/null && mv "$OUT/wars/$WAR.part" "$OUT/wars/$WAR-$RULES.txt") &
  WRITERS+=($!)
done

python3 "$HERE/cut.py" "$SRC" "$OUT/now/cut"
python3 "$ROOT/Tools/pieces_spread/cut.py" "$SRC" "$OUT/now/cut/spread_actor.cpp"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -I"$SRC" "$HERE/plan_test.cpp" -o "$OUT/now/fight_plan"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -I"$SRC" "$HERE/land_plan_test.cpp" -o "$OUT/now/land_plan"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -I"$SRC" "$HERE/sea_plan_test.cpp" -o "$OUT/now/sea_plan"
cp -u "$HERE/not_here.cpp" "$OUT/now/cut/fight_not_here.cpp"
SOURCES=("$HERE/fight_test.cpp" "$OUT/now/cut/fight_not_here.cpp" "$OUT/now/cut/fight_sea.cpp" "$OUT/now/cut/fight_actor.cpp" "$SRC/Campaign/CampaignFights.cpp" "$SRC/Campaign/CampaignLandings.cpp" "$SRC/Campaign/CampaignSeaFights.cpp")
build fight_test "$SRC" "$OUT/now" -I"$HERE"
SOURCES=("$HERE/land_test.cpp" "$OUT/now/cut/fight_not_here.cpp" "$OUT/now/cut/fight_sea.cpp" "$OUT/now/cut/fight_actor.cpp" "$SRC/Campaign/CampaignFights.cpp" "$SRC/Campaign/CampaignLandings.cpp" "$SRC/Campaign/CampaignSeaFights.cpp")
build land_test "$SRC" "$OUT/now" -I"$HERE"
SOURCES=("$HERE/hold_test.cpp" "$OUT/now/cut/hold_controller.cpp" "$OUT/now/cut/fight_not_here.cpp" "$OUT/now/cut/fight_sea.cpp" "$OUT/now/cut/fight_actor.cpp" "$SRC/Campaign/CampaignFights.cpp" "$SRC/Campaign/CampaignLandings.cpp" "$SRC/Campaign/CampaignSeaFights.cpp")
build hold_test "$SRC" "$OUT/now" -I"$HERE"
SOURCES=("$HERE/sea_test.cpp" "$OUT/now/cut/fight_not_here.cpp" "$OUT/now/cut/fight_sea.cpp" "$OUT/now/cut/spread_actor.cpp" "$SRC/Campaign/CampaignFights.cpp" "$SRC/Campaign/CampaignLandings.cpp" "$SRC/Campaign/CampaignSeaFights.cpp"
  "$SRC/Campaign/CampaignPiecesSpread.cpp" "$SRC/Campaign/CampaignTrueShipsMap.cpp")
build sea_test "$SRC" "$OUT/now" -I"$HERE"
SOURCES[0]="$HERE/hold_sea_test.cpp"
SOURCES+=("$OUT/now/cut/hold_controller.cpp")
build hold_sea_test "$SRC" "$OUT/now" -I"$HERE"
SOURCES=("$HERE/month_test.cpp" "$OUT/now/cut/month_controller.cpp" "$OUT/now/cut/fight_not_here.cpp" "$OUT/now/cut/fight_sea.cpp" "$OUT/now/cut/spread_actor.cpp" "$SRC/Campaign/CampaignFights.cpp" "$SRC/Campaign/CampaignLandings.cpp" "$SRC/Campaign/CampaignSeaFights.cpp"
  "$SRC/Campaign/CampaignPiecesSpread.cpp" "$SRC/Campaign/CampaignTrueShipsMap.cpp" "$SRC/Campaign/EnemyMoves.cpp")
build month_test "$SRC" "$OUT/now" -I"$HERE"
for WRITER in "${WRITERS[@]}"; do wait "$WRITER"; done

FAILED=0
declare -A RUNS=([plan]="fight_plan 300 1" [plan2]="fight_plan 300 2" [europe]="fight_test -Fights=${FIGHTS:-160}" [world]="fight_test -TheaterWorld -Fights=${FIGHTS:-120} -Seed=2" [far]="fight_test -Fights=40 -Seed=3 -Eye=4200" [hold]="hold_test" [holdsea]="hold_sea_test"
  [landplan]="land_plan 400 1" [landplan2]="land_plan 400 2" [coasts]="land_test -Every=${COASTS:-1}" [seaplan]="sea_plan 500 1" [seaplan2]="sea_plan 500 2" [seas]="sea_test" [farseas]="sea_test -TheaterWorld -TheaterFar -Every=${SEAS:-3} -Seed=2"
  [farcoasts]="land_test -TheaterWorld -Every=$((2 * ${COASTS:-1})) -Seed=2")
for WAR in "${WARS[@]}"; do
  WORLD=""; [ "$WAR" = "${WAR%-far}" ] || WORLD="-TheaterWorld -TheaterFar"
  for UNSEEN in "" -Blind -Dim; do RUNS[$WAR$UNSEEN]="month_test -Months=$OUT/wars/$WAR-$RULES.txt $WORLD $UNSEEN"; done
done
declare -A RUNNING=()
for NAME in "${!RUNS[@]}"; do
  while [ "$(jobs -r | wc -l)" -ge "$JOBS" ]; do sleep 0.1; done
  # shellcheck disable=SC2086
  "$OUT/now/"${RUNS[$NAME]} > "$OUT/fight-$NAME.txt" 2> /dev/null &
  RUNNING[$NAME]=$!
done
for NAME in "${!RUNS[@]}"; do
  wait "${RUNNING[$NAME]}" || FAILED=1
  echo "$NAME (${RUNS[$NAME]}):"
  sed 's/^/  /' "$OUT/fight-$NAME.txt"
done
exit $FAILED
