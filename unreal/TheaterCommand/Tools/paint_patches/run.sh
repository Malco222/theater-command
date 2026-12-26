#!/usr/bin/env bash
# The proof for tc.Speed.PaintPatches (Campaign/PaintPatches.h), without Unreal (g++ and python3 are enough): the campaign map's own
# painting of ground that changes hands, cut out of its sources, plays wars at random and is held after every change against a
# paint of everything afresh (proof.cpp tells what is checked), on Europe alone and on the whole world.
# Usage: run.sh                 the proof: three wars on either map
#        run.sh time            what a month of so many conquests costs each way, on this machine (whole world)
#        run.sh breaks          spoils the code on purpose, one line at a time (cut.py, BREAKS): each must be found
#                               (PART="0 2" and PART="1 2" are the two halves of them, to run side by side once the plain build stands)
# OUT: the folder for its files (/tmp/paint-patches). PREVIEW_SHIM: the stand-ins for Unreal's own headers (hand-written; kept with
# the campaign map's preview tool).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
GAME="$(cd "$HERE/../.." && pwd)"
OUT="${OUT:-/tmp/paint-patches}"
SHIM="${PREVIEW_SHIM:-/mnt/project-files/campaign-map-film/preview-tool/shim}"
C="g++ -std=c++20 -O2 -w -fpermissive"

one() { # one <folder> <file>: builds a file for the build in that folder
	$C -I"$1" -I"$1/shim" -I"$GAME/Source/TheaterCommand" -c "$2" -o "$1/$(basename "$2" .cpp).o" 2> "$1/$(basename "$2" .cpp).err" || echo "DID NOT BUILD: $2, see $1"
}
build() { # build <folder> [break=<name>]: the pieces the proof cuts; those it takes whole are built once, in the plain build
	rm -rf "$1"; mkdir -p "$1"; python3 "$HERE/cut.py" "$GAME" "$1" "$SHIM" "${@:2}" || return 1
	local F Name Heads=1
	[ $# -gt 1 ] && diff -rq -x '*.cpp' -x '*.inc' "$1/Campaign" "$OUT/plain/Campaign" > /dev/null && diff -rq "$1/shim" "$OUT/plain/shim" > /dev/null && Heads=0
	for F in "$HERE/proof.cpp" "$1"/Campaign/*.cpp; do
		# (a spoiled build takes what the spoiled line does not touch from the plain one)
		Name="$(basename "$F" .cpp)"
		if [ $Heads = 0 ] && { [ "$Name" = proof ] && diff -q <(cat "$1"/*.inc) <(cat "$OUT"/plain/*.inc) > /dev/null || cmp -s "$F" "$OUT/plain/Campaign/$Name.cpp"; }; then cp "$OUT/plain/$Name.o" "$1/"; else one "$1" "$F" & fi
	done; wait
	if [ $# -eq 1 ]; then
		for F in "$1/shim/shim.cpp" "$GAME"/Source/TheaterCommand/Campaign/{CampaignMapData,CampaignClimate,CampaignWorldRivers,CampaignFilmLook,CampaignSnowLook}.cpp; do one "$1" "$F" & done; wait
		mkdir -p "$1/whole"; mv "$1"/{shim,CampaignMapData,CampaignClimate,CampaignWorldRivers,CampaignFilmLook,CampaignSnowLook}.o "$1/whole/"
	fi
	g++ "$1"/*.o "$OUT"/plain/whole/*.o -o "$1/proof" -lpthread
}
mkdir -p "$OUT"
[ -n "${PART:-}" ] && [ -x "$OUT/plain/proof" ] || build "$OUT/plain" || { echo "FAIL: did not build"; exit 1; }
P="$OUT/plain/proof"

if [ "${1:-}" = time ]; then exec "$P" "$GAME" -TheaterWorld -Time; fi
if [ "${1:-}" = breaks ]; then
	FAULTS=0
	while IFS= read -r NAME; do
		D="$OUT/break-$(echo "$NAME" | tr -c 'a-z\n' '-')"
		build "$D" "break=$NAME" || { FAULTS=$((FAULTS + 1)); continue; }
		# (whichever war shows it first; a program that breaks down shows it as well. A fault that needs a rare month, such as a sheet
		# taken off the shelf after land beside it fell, may take a few wars)
		SAW=""
		for S in 2 3 4 5 6; do
			( "$D/proof" "$GAME" -TheaterWorld -Moves=9 -Seed=$((S + 10)) -OneOnly -StopAtFault > "$D/world.out" 2>&1; [ $? -gt 1 ] && echo "  move: the program broke down" >> "$D/world.out"; exit 0 ) 2> /dev/null & WORLD=$!
			"$D/proof" "$GAME" -Moves=18 -Seed=$S -OneOnly -StopAtFault > "$D/europe.out" 2>&1; [ $? -gt 1 ] && echo "  move: the program broke down" >> "$D/europe.out"
			grep -q '^  move' "$D/europe.out" && pkill -P $WORLD
			{ wait $WORLD; } 2> /dev/null
			SAW="$(grep -h -m1 '^  move' "$D/europe.out" "$D/world.out" | head -1)"
			[ -n "$SAW" ] && break
		done
		if [ -n "$SAW" ]; then echo "found: $NAME:$SAW"; else echo "NOT FOUND: $NAME"; FAULTS=$((FAULTS + 1)); fi
		rm -rf "$D"
	done < <(python3 "$HERE/cut.py" breaks | { [ $# -gt 1 ] && grep -F -- "$2" || cat; } | awk -v P="${PART:-0 1}" 'BEGIN { split(P, Of, " ") } NR % Of[2] == Of[1]')
	[ "$FAULTS" -eq 0 ] && echo "PASS: every fault made on purpose was found" || { echo "FAIL: $FAULTS"; exit 1; }
	exit 0
fi
for S in 1 2 3; do "$P" "$GAME" -Moves=18 -Seed=$S > "$OUT/europe-$S.out" 2>&1 & done; wait
for S in 11 12 13; do "$P" "$GAME" -TheaterWorld -Moves=9 -Seed=$S -OneOnly > "$OUT/world-$S.out" 2>&1 & done; wait
FAULTS=0
for F in europe-1 europe-2 europe-3 world-11 world-12 world-13; do
	if grep -q "^PROOF HOLDS" "$OUT/$F.out"; then echo "PASS $F: $(grep '^switch 1' "$OUT/$F.out")"; else echo "FAIL $F:"; tail -20 "$OUT/$F.out"; FAULTS=$((FAULTS + 1)); fi
done
grep -h "^switch 0\|^side by side\|^the switch turned" "$OUT/europe-1.out"
[ "$FAULTS" -eq 0 ] && echo "PASS: every check" || { echo "FAIL: $FAULTS"; exit 1; }
