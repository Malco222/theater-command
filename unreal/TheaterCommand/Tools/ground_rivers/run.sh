#!/bin/bash
# The proof for tc.Speed.RiversNear, tc.Speed.SunMarch (Campaign/CampaignGround.cpp) and tc.Speed.HeightsOnce
# (Campaign/CampaignTerrain.cpp), 25 December 2026. The game's own painter of the ground is built twice against
# hand-written stand-ins for Unreal: as it stood before the switches (BEFORE, a checkout of the commit before them)
# and as it stands in this tree. Each then paints Europe's own sheet, the world's coarse sheet and every fine sheet
# the map rules beyond Europe, on the whole world and on the smaller chart, and the bytes of every picture and list
# the painter keeps are held against each other with cmp: before against all three switches on, and before against
# all off (the sheets of before are painted once, and both are held against them as they come). With one switch on
# and the others off the painter as it stands paints them all again, and the sum of each sheet's bytes is held
# against the sum from before. First of all the heights SunMarch rests on (FCampaignTerrain::MetresAtMost) are held
# against the true heights at 36 places in every cell of the world's heights, and terrains that share one list of the
# map's heights against terrains with a list each.
#
#   BEFORE=/path/to/older/unreal/TheaterCommand Tools/ground_rivers/run.sh
#
# SHIM is the folder of stand-in headers: those of the campaign map's cloud preview, which are kept outside the
# repository (/mnt/project-files/campaign-map-film/preview-tool/shim). OUT is where the two programs and the logs go.
# CXX is the compiler. JOBS is how many of the fine sheets' parts run side by side (each is three programs and two cmps).
# Needs no Mac and no Unreal.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
AFTER="$(cd "$HERE/../.." && pwd)"
BEFORE="${BEFORE:?BEFORE: the TheaterCommand folder of a checkout from before the switch}"
SHIM="${SHIM:-/mnt/project-files/campaign-map-film/preview-tool/shim}"
OUT="${OUT:-/tmp/ground_rivers}"
CXX="${CXX:-g++}"
JOBS="${JOBS:-2}"
if [ ! -f "$BEFORE/../../src/generated/campaign-map.json" ] || [ ! -d "$BEFORE/../../data/campaign" ]; then
	echo "BEFORE has no src/generated and data/campaign two folders up: the painter reads the map from there, so give a whole checkout"
	exit 1
fi
mkdir -p "$OUT"

build() { # <tree> <name> [flags]
	local S="$1/Source/TheaterCommand" O="$OUT/obj-$2"
	mkdir -p "$O"
	local Files=("$SHIM/shim.cpp" "$HERE/rivers_proof.cpp")
	for Name in CampaignGround CampaignTerrain CampaignMapData CampaignClimate CampaignWorldRivers CampaignFilmLook CampaignSnowLook; do
		[ -f "$S/Campaign/$Name.cpp" ] && Files+=("$S/Campaign/$Name.cpp")
	done
	local Failed=0
	for File in "${Files[@]}"; do
		( "$CXX" -std=c++20 -O2 -w -fpermissive -I"$SHIM" -I"$S" ${3:-} -c "$File" -o "$O/$(basename "$File" .cpp).o" 2> "$O/$(basename "$File" .cpp).err" || { echo "DID NOT BUILD: $File"; grep error "$O/$(basename "$File" .cpp).err" | head -20; } ) &
	done
	wait
	"$CXX" "$O"/*.o -o "$OUT/$2" -lpthread || Failed=1
	return $Failed
}

echo "Building the painter as it stood ($BEFORE) and as it stands ($AFTER) with $CXX"
build "$BEFORE" before || exit 1
build "$AFTER" after "-DPROOF_HAS_SWITCH -DPROOF_HAS_SUN -DPROOF_HAS_HEIGHTS" || exit 1

Verdicts="$OUT/verdicts.txt"
: > "$Verdicts"
told() { # <log name> <the log name of the same sheets painted before>: what a cmp that has ended says
	local Log="$OUT/$1" Was="$OUT/$2"
	if [ "$(cat "$Log.status")" = 0 ] \
		&& grep -q "^In all" "$Was.before.txt" && grep -q "^In all" "$Log.after.txt" \
		&& [ "$(grep '^In all' "$Was.before.txt")" = "$(grep '^In all' "$Log.after.txt")" ]; then
		echo "the same: $1 ($(grep -c 'painted in' "$Log.after.txt") sheets, $(grep '^In all' "$Log.after.txt" | sed 's/In all //; s/ written.*//'))" | tee -a "$Verdicts"
	else
		echo "DIFFERENT OR BROKEN: $1 (see $Log.* and $Was.before.txt)" | tee -a "$Verdicts"
	fi
}
hold() { # <log name> <which> <part> <chart's words...>: before against all switches on and against all off
	local Name="$1" Which="$2" Part="$3" Switch
	shift 3
	local Ended=()
	for Switch in 7 0; do
		local Log="$OUT/$Name-switch$Switch"
		rm -f "$Log.pipe" "$Log.status"
		mkfifo "$Log.pipe"
		( cmp "$Log.pipe" <("$OUT/after" "$AFTER" "$Switch" "$Which" "$Part" "$@" 2> "$Log.after.txt") > "$Log.cmp.txt" 2>&1; echo $? > "$Log.status" ) &
		Ended+=($!)
	done
	"$OUT/before" "$BEFORE" 0 "$Which" "$Part" "$@" 2> "$OUT/$Name.before.txt" | tee -p "$OUT/$Name-switch7.pipe" > "$OUT/$Name-switch0.pipe"
	wait "${Ended[@]}"
	for Switch in 7 0; do
		rm -f "$OUT/$Name-switch$Switch.pipe"
		told "$Name-switch$Switch" "$Name"
	done
}

# (what SunMarch rests on: the bound is nowhere below the height)
if "$OUT/after" "$AFTER" 0 tops -TheaterWorld -TheaterFar > /dev/null 2> "$OUT/tops.txt" && grep -q "^TOPS HOLD" "$OUT/tops.txt"; then
	echo "the same: tops ($(grep -c . "$OUT/tops.txt") lines; $(grep '^Tops: [0-9]' "$OUT/tops.txt" | head -1 | sed 's/^Tops: //'))" | tee -a "$Verdicts"
else
	echo "DIFFERENT OR BROKEN: tops (see $OUT/tops.txt)" | tee -a "$Verdicts"
fi

# (what HeightsOnce rests on: the shared list answers as a terrain's own does)
if "$OUT/after" "$AFTER" 0 heights -TheaterWorld -TheaterFar > /dev/null 2> "$OUT/heights.txt" && grep -q "^HEIGHTS HOLD" "$OUT/heights.txt"; then
	echo "the same: heights ($(grep '^Heights: [0-9]' "$OUT/heights.txt" | sed 's/^Heights: //'))" | tee -a "$Verdicts"
else
	echo "DIFFERENT OR BROKEN: heights (see $OUT/heights.txt)" | tee -a "$Verdicts"
fi

sums() { # <log name> <switches> <the log name of the same sheets painted before> <which> <part> <chart's words...>
	local Name="$1" Log="$OUT/$1" Switch="$2" Was="$OUT/$3" Which="$4" Part="$5"
	shift 5
	"$OUT/after" "$AFTER" "$Switch" "$Which" "$Part" "$@" > /dev/null 2> "$Log.after.txt"
	if grep -q "^In all" "$Log.after.txt" \
		&& [ "$(grep -o 'sum [0-9a-f]*' "$Was.before.txt")" = "$(grep -o 'sum [0-9a-f]*' "$Log.after.txt")" ] \
		&& [ "$(grep '^In all' "$Was.before.txt")" = "$(grep '^In all' "$Log.after.txt")" ]; then
		echo "the same: $Name by its sums ($(grep -c 'painted in' "$Log.after.txt") sheets, $(grep '^In all' "$Log.after.txt" | sed 's/In all //; s/ written.*//'))" | tee -a "$Verdicts"
	else
		echo "DIFFERENT OR BROKEN: $Name (see $Log.after.txt and $Was.before.txt)" | tee -a "$Verdicts"
	fi
}

for Chart in whole americas none; do
	case $Chart in
		whole) Words="-TheaterWorld -TheaterFar" ;;
		americas) Words="-TheaterWorld" ;;
		none) Words="" ;;
	esac
	hold "$Chart-europe" europe 0/1 $Words &
	if [ $Chart != none ]; then
		hold "$Chart-coarse" coarse 0/1 $Words &
	fi
	wait
	if [ $Chart != none ]; then
		for Part in $(seq 0 $((JOBS - 1))); do
			hold "$Chart-fine-part$Part" fine "$Part/$JOBS" $Words &
		done
		wait
	fi
done
# (one switch without the others: the painter as it stands, by its sums against the bytes painted before)
for Switch in 1 2 4; do
	for Chart in whole americas none; do
		case $Chart in
			whole) Words="-TheaterWorld -TheaterFar" ;;
			americas) Words="-TheaterWorld" ;;
			none) Words="" ;;
		esac
		sums "$Chart-europe-switch$Switch" $Switch "$Chart-europe" europe 0/1 $Words &
		if [ $Chart != none ]; then
			sums "$Chart-coarse-switch$Switch" $Switch "$Chart-coarse" coarse 0/1 $Words &
		fi
		wait
		if [ $Chart != none ]; then
			for Part in $(seq 0 $((JOBS - 1))); do
				sums "$Chart-fine-part$Part-switch$Switch" $Switch "$Chart-fine-part$Part" fine "$Part/$JOBS" $Words &
			done
			wait
		fi
	done
done
Same=$(grep -c "^the same" "$Verdicts")
Other=$(grep -vc "^the same" "$Verdicts")
echo "Each sheet's time of painting, before and after, is in $OUT/*.before.txt and *.after.txt."
if [ "$Other" -eq 0 ] && [ "$Same" -ge 1 ]; then
	echo "PASS: $Same runs, every byte the painter keeps is the same before and after"
	exit 0
fi
echo "FAIL: $Other of $((Same + Other)) runs differ or broke"
exit 1
