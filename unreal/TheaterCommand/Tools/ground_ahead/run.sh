#!/bin/bash
# The proof for tc.Speed.GroundAhead (Campaign/GroundAhead.cpp), 25 December 2026: the campaign table's ground, begun on
# threads of its own as the game starts, is the ground the table made for itself. The lines of ACampaignMapActor that make
# the ground, its paint and its pictures are cut out of the actor's file as they stood before the switch and as they stand
# (pieces.py), and compiled with the game's own painter against hand-written stand-ins for Unreal (shim/). Each program
# writes the map's data, both terrains, every list of both paints, every picture with its smaller copies and its kind, in
# the order they were made, and what the materials were given; cmp holds the files against each other:
#   - with the switch off, with it on, and with it on and a head start such as the Mac gives;
#   - on the whole world, on the smaller map with the Americas and on Europe alone; with the film look and the land's
#     painted sheets on and off; with tc.Speed.RiversNear, HeightsOnce and SunMarch on and off;
#   - where what was begun may not be taken: a switch or the height scale changed in between, a map that cannot be read, a
#     build without the whole world's chart; and a game that quits before any table;
#   - and once each under the address and the thread sanitizer.
#
#   BEFORE=/path/to/older/unreal/TheaterCommand Tools/ground_ahead/run.sh [quick]
#
# BEFORE is the TheaterCommand folder of a checkout from before the switch (8ec0e8997). "quick" leaves out the sanitizers
# and all but the whole world. OUT is where the programs and logs go, CXX the compiler, HANDS how many threads a loop is
# spread over. Needs no Mac and no Unreal, and some 2 GB of room; about 15 minutes on four cores, 4 of them for "quick".
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
AFTER="$(cd "$HERE/../.." && pwd)"
BEFORE="${BEFORE:?BEFORE: the TheaterCommand folder of a checkout from before the switch}"
OUT="${OUT:-/tmp/ground_ahead}"
CXX="${CXX:-g++}"
QUICK="${1:-}"
mkdir -p "$OUT"
[ -f "$BEFORE/../../src/generated/campaign-map.json" ] || { echo "BEFORE has no src/generated two folders up: give a whole checkout"; exit 1; }

build() { # <tree> <name> [flags]
	local S="$1/Source/TheaterCommand" O="$OUT/obj-$2" Name="$2" Tree="$1" File
	shift 2
	mkdir -p "$O"
	python3 "$HERE/pieces.py" "$Tree" "$O" > "$O/pieces.txt" || return 1
	local Files=("$HERE/shim/shim.cpp" "$HERE/ahead_proof.cpp") Made=()
	for File in CampaignGround CampaignTerrain CampaignMapData CampaignClimate CampaignWorldRivers CampaignFilmLook CampaignSnowLook CampaignTextures CampaignTrueLand GroundAhead; do
		[ -f "$S/Campaign/$File.cpp" ] && Files+=("$S/Campaign/$File.cpp")
	done
	for File in "${Files[@]}"; do
		Made+=("$O/$(basename "$File" .cpp).o")
		( "$CXX" -std=c++20 -O2 -w -fpermissive -I"$O" -I"$HERE/shim" -I"$S" "$@" -c "$File" -o "$O/$(basename "$File" .cpp).o" 2> "$O/$(basename "$File" .cpp).err" \
			|| { echo "DID NOT BUILD: $File"; grep -m 12 error "$O/$(basename "$File" .cpp).err"; touch "$O/failed"; } ) &
	done
	wait
	[ ! -f "$O/failed" ] && "$CXX" "$@" "${Made[@]}" -o "$OUT/$Name" -lpthread
}

echo "Building the table's ground as it stood ($BEFORE) and as it stands ($AFTER)"
build "$BEFORE" before || exit 1
build "$AFTER" after -DPROOF_AHEAD || exit 1

Verdicts="$OUT/verdicts.txt"
: > "$Verdicts"
say() { echo "$1" | tee -a "$Verdicts"; }
took() { grep -o 'made in [0-9.]* s$' "$OUT/$1.txt" | tail -1 | sed 's/made in //'; }

was() { # <name> <ship list> <tree to read from> <words...>: the table as it was made before the switch
	local Name="$1" List="$2" Tree="$3"
	shift 3
	SHIPLIST="$List" "$OUT/before" "$Tree" "$OUT/$Name.was" "$@" 2> "$OUT/$Name.was.txt" || say "BROKEN: $Name before"
}
now() { # <name> <the one from before> <what the log must hold> <ship list> <tree to read from> <words...>
	local Name="$1" Was="$2" Must="$3" List="$4" Tree="$5" Ended
	shift 5
	SHIPLIST="$List" "$OUT/after" "$Tree" "$OUT/$Name.now" "$@" 2> "$OUT/$Name.txt"
	Ended=$?
	if [ $Ended -eq 0 ] && cmp "$OUT/$Was.was" "$OUT/$Name.now" > "$OUT/$Name.cmp.txt" 2>&1 && { [ -z "$Must" ] || grep -q -- "$Must" "$OUT/$Name.txt"; }; then
		say "the same: $Name ($(stat -c %s "$OUT/$Name.now") bytes; the ground in $(took "$Was.was") before, $(took "$Name") now)"
	else
		say "DIFFERENT OR BROKEN: $Name (ended $Ended; see $OUT/$Name.*)"
	fi
	rm -f "${OUT:?}/${Name:?}.now"
}
done_with() { rm -f "${OUT:?}/${1:?}.was"; }

ON="tc.Speed.GroundAhead=1"
Done="Ground ahead: done"
Not="not what the table asks for now"
Looks="tc.Map.Film=1,tc.Map.TrueWoods=1,tc.Map.TrueFields=1,tc.Map.TrueSmoke=1,tc.Map.TrueTowns=1"
Fast="tc.Speed.RiversNear=1,tc.Speed.HeightsOnce=1"
Whole="-TheaterWorld -TheaterFar"

for Chart in whole americas none; do
	[ "$QUICK" = quick ] && [ $Chart != whole ] && continue
	case $Chart in whole) Words="$Whole" ;; americas) Words="-TheaterWorld" ;; none) Words="" ;; esac
	for Set in "film-fast:$Looks,$Fast" "film:$Looks" "plain-fast:$Fast,tc.Speed.SunMarch=1" "plain:tc.Speed.RiversNear=0"; do
		[ "$QUICK" = quick ] && [ "${Set%%:*}" != film-fast ] && continue
		Name="$Chart-${Set%%:*}"
		List="${Set#*:}"
		was "$Name" "$List" "$BEFORE" $Words
		now "$Name-off" "$Name" "" "$List" "$AFTER" $Words
		grep -q "Ground ahead" "$OUT/$Name-off.txt" && say "BROKEN: $Name-off began something"
		now "$Name-on" "$Name" "$Done" "$List,$ON" "$AFTER" $Words
		[ "${Set%%:*}" = film-fast ] && HEAD=3.6 now "$Name-on-headstart" "$Name" "$Done" "$List,$ON" "$AFTER" $Words
		done_with "$Name"
	done
done

# (what was begun may not be taken)
List="$Looks,$Fast"
was changed "$List" "$BEFORE" $Whole
# (a list of its own for each terrain shows in the file: held against the table from before with HeightsOnce off)
was changed-heights "$Looks,tc.Speed.RiversNear=1" "$BEFORE" $Whole
LATER="tc.Speed.RiversNear=0" now changed-rivers changed "$Not" "$List,$ON" "$AFTER" $Whole
LATER="tc.Speed.SunMarch=1" now changed-sun changed "$Not" "$List,$ON" "$AFTER" $Whole
LATER="tc.Speed.HeightsOnce=0" now changed-heights-off changed-heights "$Not" "$List,$ON" "$AFTER" $Whole
done_with changed-heights
SCALE=1.1 was scale "$List" "$BEFORE" $Whole
SCALE=1.1 now scale-changed scale "$Not" "$List,$ON" "$AFTER" $Whole
done_with scale
# (the switch, and a look against the ship list's, given on the launch's line for a run)
Set="-TheaterSet=$ON,tc.Map.Film=0,tc.Speed.RiversNear=0,tc.Map.TrueFields=0"
was set-word "$List" "$BEFORE" $Whole "$Set"
now set-word-on set-word "$Done" "$List" "$AFTER" $Whole "$Set"
done_with set-word
now set-word-off changed "" "$List,$ON" "$AFTER" $Whole "-TheaterSet=tc.Speed.GroundAhead=0"
grep -q "Ground ahead" "$OUT/set-word-off.txt" && say "BROKEN: -TheaterSet could not turn it off"
# (a map that cannot be read, and a build without the whole world's chart)
Empty="$OUT/no-map/unreal/TheaterCommand"
mkdir -p "$Empty/Content"
was no-map "$List" "$Empty" $Whole
now no-map-on no-map "could not be read ahead" "$List,$ON" "$Empty" $Whole
grep -q "COULD NOT BE BUILT" "$OUT/no-map-on.txt" || say "BROKEN: no-map-on built a table from nothing"
done_with no-map
Less="$OUT/no-whole/unreal/TheaterCommand"
mkdir -p "$Less" "$OUT/no-whole/src/generated" "$OUT/no-whole/data"
ln -sfn "$AFTER/Content" "$Less/Content"
ln -sfn "$(cd "$AFTER/../../data/campaign" && pwd)" "$OUT/no-whole/data/campaign"
for File in "$AFTER"/../../src/generated/*; do
	[ "$(basename "$File")" = world-whole.json ] || ln -sfn "$(realpath "$File")" "$OUT/no-whole/src/generated/$(basename "$File")"
done
was no-whole "$List" "$Less" $Whole
now no-whole-on no-whole "$Done" "$List,$ON" "$Less" $Whole
done_with no-whole
# (the game quits as it starts: its threads go home, and nothing is left hanging)
if QUIT=1 SHIPLIST="$List,$ON" timeout 120 "$OUT/after" "$AFTER" /dev/null $Whole 2> "$OUT/quit.txt" && grep -q "^THE MODULE ENDED" "$OUT/quit.txt"; then
	say "the same: quit (the module ends with its threads home)"
else
	say "BROKEN: quit (see $OUT/quit.txt)"
fi

if [ "$QUICK" != quick ]; then
	for Kind in address thread; do
		build "$AFTER" "after-$Kind" -DPROOF_AHEAD -fsanitize=$Kind -g || say "BROKEN: $Kind did not build"
		SHIPLIST="$List,$ON" HEAD=1 "$OUT/after-$Kind" "$AFTER" "$OUT/$Kind.now" $Whole 2> "$OUT/$Kind.txt"
		Ended=$?
		if [ $Ended -eq 0 ] && ! grep -q "Sanitizer" "$OUT/$Kind.txt" && grep -q "$Done" "$OUT/$Kind.txt" && cmp "$OUT/changed.was" "$OUT/$Kind.now"; then
			say "the same: $Kind sanitizer, with nothing to say"
		else
			say "BROKEN: $Kind sanitizer (ended $Ended; see $OUT/$Kind.txt)"
		fi
		rm -f "${OUT:?}/${Kind:?}.now"
	done
fi
done_with changed
Same=$(grep -c "^the same" "$Verdicts")
Other=$(grep -vc "^the same" "$Verdicts")
if [ "$Other" -eq 0 ] && [ "$Same" -ge 1 ]; then
	echo "PASS: $Same runs, every byte of the table's ground and its pictures is the same before and after"
	exit 0
fi
echo "FAIL: $Other of $((Same + Other)) runs differ or broke"
exit 1
