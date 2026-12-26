#!/usr/bin/env bash
# The proof for tc.Speed.LandOnce and tc.Speed.LandQuick, without Unreal (g++ and python3 are enough): the game's own laying of
# the map's rivers, bridges and railways, cut out of its sources, lays the land the rules give on both maps.
#   1. as it comes, against the sources from before the switches: the same bytes in every point, ink, face and bridge;
#   2. laid by many (LandQuick) and kept for a second war (LandOnce) against the plain laying: the same bytes, in summer, in
#      winter, by night, under a haze, with the old rivers, with the inks switch off, and with fine sheets standing.
# Usage: run.sh <a TheaterCommand folder from before the switches> <small.json> <world.json> [folder for its files]
#   e.g. git archive 7c7b216e2 unreal/TheaterCommand/Source | tar x -C /tmp/before
#   The two .json files are what the rules' land() answers on the smaller and on the whole map (a saved war of either will do).
# PREVIEW_SHIM: the stand-ins for Unreal's own headers (hand-written; kept with the campaign map's preview tool).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
GAME="$(cd "$HERE/../.." && pwd)"
BEFORE="$1"; SMALL="$2"; WORLD="$3"; OUT="${4:-/tmp/land-quick}"
SHIM="${PREVIEW_SHIM:-/mnt/project-files/campaign-map-film/preview-tool/shim}"

build() { # build <TheaterCommand folder> <name>
	local ROOT="$1" OBJ="$OUT/obj-$2" F
	mkdir -p "$OBJ" && python3 "$HERE/cut.py" "$ROOT" "$OBJ" "$SHIM" || return 1
	for F in "$OBJ/shim/shim.cpp" "$HERE/land_proof.cpp" "$ROOT"/Source/TheaterCommand/Campaign/{CampaignTerrain,CampaignMapData,CampaignClimate,CampaignWorldRivers,CampaignFilmLook}.cpp; do
		g++ -std=c++20 -O2 -w -fpermissive -I"$OBJ/shim" -I"$OBJ" -I"$ROOT/Source/TheaterCommand" -c "$F" -o "$OBJ/$(basename "$F" .cpp).o" 2> "$OBJ/$(basename "$F" .cpp).err" || echo "DID NOT BUILD: $F, see $OBJ" &
	done
	wait
	g++ "$OBJ"/*.o -o "$OUT/proof-$2" -lpthread
}
rm -f "$OUT"/proof-* "$OUT"/*.out
build "$BEFORE" before && build "$GAME" after || { echo "FAIL: did not build"; exit 1; }

FAULTS=0
CASES="summer winter-night-haze winter-haze-inks-off old-rivers sheets-standing"
one() { # one <map> <case>
	local JSON="$SMALL" MORE=""
	if [ "$1" = world ]; then JSON="$WORLD"; MORE=-TheaterWorld; fi
	"$OUT/proof-before" "$GAME" "$JSON" -Only="$2" $MORE > "$OUT/$1-$2-before.out" 2> "$OUT/$1-$2-before.err"
	"$OUT/proof-after" "$GAME" "$JSON" -Only="$2" $MORE > "$OUT/$1-$2-after.out" 2> "$OUT/$1-$2-after.err"
}
for MAP in small world; do for CASE in $CASES; do
	[ "$MAP $CASE" = "small sheets-standing" ] && continue # (the smaller map has no wider chart)
	while [ "$(jobs -rp | wc -l)" -ge "${JOBS_AT_ONCE:-3}" ]; do wait -n; done
	one $MAP $CASE &
done; done
wait
for MAP in small world; do for CASE in $CASES; do
	[ "$MAP $CASE" = "small sheets-standing" ] && continue
	WAS="$(grep '^[a-z-]* plain ' "$OUT/$MAP-$CASE-before.out")"; IS="$(grep '^[a-z-]* plain ' "$OUT/$MAP-$CASE-after.out")"
	if [ -n "$WAS" ] && [ "$WAS" = "$IS" ]; then echo "PASS $MAP, as it comes, as before the switches: $IS"; else echo "FAIL $MAP $CASE: before: $WAS; now: $IS"; FAULTS=$((FAULTS + 1)); fi
	if grep -q "^PROOF HOLDS" "$OUT/$MAP-$CASE-after.out"; then echo "PASS $MAP, $CASE: $(tail -1 "$OUT/$MAP-$CASE-after.out")"; else echo "FAIL $MAP, $CASE:"; grep -v " bytes$" "$OUT/$MAP-$CASE-after.out"; FAULTS=$((FAULTS + 1)); fi
done; done
grep -h "plain:\|quick:\|once-second:" "$OUT"/world-summer-after.err "$OUT"/small-summer-after.err
[ "$FAULTS" -eq 0 ] && echo "PASS: every check" || { echo "FAIL: $FAULTS"; exit 1; }
