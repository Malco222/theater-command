#!/bin/bash
# The proof for tc.Speed.TownsChanged (Campaign/CampaignMapActor.cpp, Campaign/TownSums.cpp), 25 December 2026: with the
# switch on, the campaign map's towns stand exactly as with it off, after every kind of rebuilding a sitting brings, and
# only the squares of country whose towns came out different are laid again.
#
# The building of the towns is cut out of the game's own sources (cut.py) and compiled against hand-written stand-ins for
# Unreal (shim/); the towns themselves are raised by the game's own Township, cut by Tools/true_towns
# and built on Tools/true_land/shim (town_side.cpp: the two halves have different stand-ins, and plain numbers cross
# between them, towns_wire.h). towns_proof.cpp takes two tables through the same sitting, one with the switch off and one
# with it on, and holds everything they leave against each other after each building: see its head for what is held.
#   - sum_check: the sum itself is XXH64 (known answers of the reference library), under the address sanitizer;
#   - Europe's map with every step, the smaller map with the Americas and the whole world without the last part;
#   - Europe once under the thread sanitizer (the sums are worked out on the pool's threads);
#   - with BEFORE, the sources from before the switch built the same way: every building they make has, byte for byte,
#     what the sources as they stand make with the switch off;
#   - "mistakes": the kinds of mistake the switch could hide are planted one at a time, and the proof must fail on each.
#
#   [BEFORE=/path/to/older/unreal/TheaterCommand] Tools/towns_changed/run.sh [quick|mistakes]
#
# BEFORE is the TheaterCommand folder of a checkout from before the switch (4aef2c6ca); only its Source is read. "quick" is
# Europe's map and the sum alone (about 2 minutes); the whole takes about 12 minutes on four cores, "mistakes" about 4.
# OUT is where the programs and logs go (under 100 MB), CXX the compiler. Needs no Mac and no Unreal.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
AFTER="$(cd "$HERE/../.." && pwd)"
BEFORE="${BEFORE:-}"
OUT="${OUT:-/tmp/towns_changed}"
CXX="${CXX:-g++}"
WHAT="${1:-}"
[ -f "$AFTER/../../src/generated/campaign-map.json" ] && [ -f "$AFTER/../../data/campaign/nations.json" ] || { echo "No src/generated or data/campaign two folders up (the maps are read from there): run it from a whole checkout"; exit 1; }
mkdir -p "$OUT"
Verdicts="$OUT/verdicts.txt"
: > "$Verdicts"
say() { echo "$1" | tee -a "$Verdicts"; }

compile() { # <object folder> <file> <flags...>: one file of the map's half
	local O="$1" File="$2" Name
	shift 2
	Name="$(basename "$File" .cpp)"
	"$CXX" -std=c++20 -O2 -w -fpermissive -I"$HERE/shim" -I"$O" -I"$HERE" "$@" -c "$File" -o "$O/$Name.o" 2> "$O/$Name.err" \
		|| { echo "DID NOT BUILD: $File"; grep -m 12 error "$O/$Name.err"; touch "$O/failed"; }
}

build() { # <tree> <name> [flags]: both halves from that tree's sources
	local Tree="$1" Name="$2" S="$1/Source/TheaterCommand" O="$OUT/obj-$2" File
	shift 2
	rm -rf "${O:?}"
	mkdir -p "$O"
	python3 "$AFTER/Tools/true_towns/cut.py" "$S/Campaign/CampaignMiniatures.h" "$S/Campaign/CampaignMiniatures.cpp" "$O" > "$O/cut.txt" || return 1
	python3 "$HERE/cut.py" "$Tree" "$O" "$AFTER/Tools/true_towns" >> "$O/cut.txt" || return 1
	( "$CXX" -std=c++20 -O2 -w "$@" -I"$AFTER/Tools/true_land/shim" -I"$O" -I"$HERE" -idirafter "$S" -c "$HERE/town_side.cpp" -o "$O/town_side.o" 2> "$O/town_side.err" \
		|| { echo "DID NOT BUILD: town_side.cpp"; grep -m 12 error "$O/town_side.err"; touch "$O/failed"; } ) &
	local Files=("$HERE/towns_proof.cpp" "$HERE/shim/shim.cpp")
	for File in TownSums CampaignTerrain CampaignMapData CampaignClimate CampaignWorldRivers CampaignFilmLook; do
		[ -f "$S/Campaign/$File.cpp" ] && Files+=("$S/Campaign/$File.cpp")
	done
	for File in "${Files[@]}"; do
		compile "$O" "$File" "$@" -I"$S" &
	done
	wait
	[ ! -f "$O/failed" ] && "$CXX" "$@" "$O"/*.o -o "$OUT/$Name" -lpthread
}

sitting() { # <program> <name> <words...>: one map through the whole sitting; the maps are read from the tree as it stands
	local Program="$1" Name="$2"
	shift 2
	"$OUT/$Program" "$AFTER" "$@" > "$OUT/$Name.out" 2> "$OUT/$Name.err"
}

holds() { # <name> <the least buildings>: the sitting's last line, and how much was spared where a war opens
	local Name="$1" Least="$2" Last Held
	Last="$(tail -1 "$OUT/$Name.out")"
	Held="$(echo "$Last" | sed -n 's/^PROOF HOLDS: \([0-9]*\) buildings.*/\1/p')"
	if [ -n "$Held" ] && [ "$Held" -ge "$Least" ] && ! grep -q "^FAULT" "$OUT/$Name.out"; then
		say "as it should  $Name: $Last ($(grep -E '^(plots|yards|wrecks|a yard moved): kept' "$OUT/$Name.err" | sed 's/: kept [0-9]* ms,/:/; s/ meshes laid again.*//' | paste -sd ';' - | sed 's/;/; /g'))"
	else
		say "FAULT  $Name: ${Last:-nothing said}"
		grep -m 6 "^FAULT" "$OUT/$Name.out" | tee -a "$Verdicts"
	fi
}

asbefore() { # <name>: every building of the sources from before the switch, in the sources as they stand with it off
	local Name="$1" Were Both
	grep " plain " "$OUT/$Name.was.out" > "$OUT/$Name.was.plain"
	grep " plain " "$OUT/$Name.out" | grep -F -x -f "$OUT/$Name.was.plain" > "$OUT/$Name.both.plain"
	Were="$(wc -l < "$OUT/$Name.was.plain")"
	Both="$(wc -l < "$OUT/$Name.both.plain")"
	if [ "$Were" -ge 25 ] && [ "$Were" = "$Both" ]; then
		say "as it should  $Name: as it comes, all $Were buildings are byte for byte those of the sources from before the switch"
	else
		say "FAULT  $Name: as it comes, only $Both of $Were buildings are those of the sources from before the switch"
		grep -v -F -x -f "$OUT/$Name.both.plain" "$OUT/$Name.was.plain" | head -4 | tee -a "$Verdicts"
	fi
}

# ---- the sum
S="$AFTER/Source/TheaterCommand"
sum_check() { # <name> <TownSums.h's folder> <TownSums.cpp>: built with the sanitizers, and asked
	"$CXX" -std=c++20 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$HERE/shim" -I"$2" "$HERE/sum_check.cpp" "$3" -o "$OUT/$1" 2> "$OUT/$1.err" || return 2
	"$OUT/$1" > "$OUT/$1.out" 2>> "$OUT/$1.err"
}

if [ "$WHAT" = mistakes ]; then
	# ---- the kinds of mistake the switch could hide, one at a time: each must be caught
	[ -x "$OUT/after" ] || build "$AFTER" after || { say "BROKEN: the sources as they stand did not build"; exit 2; }
	plant() { # <file> <to> <old> <new>...: the file with each old text, found once, made the new
		python3 - "$@" <<'PLANT'
import sys
text = open(sys.argv[1]).read()
for old, new in zip(sys.argv[3::2], sys.argv[4::2]):
    if text.count(old) != 1:
        sys.exit(f"plant: {text.count(old)} times, not once: {old}")
    text = text.replace(old, new)
open(sys.argv[2], "w").write(text)
PLANT
	}
	mistake() { # <name> <words of the sitting> <old> <new>...: planted in the towns' building, the proof must fail
		local Name="$1" Words="$2" O="$OUT/obj-mistake-$1"
		shift 2
		rm -rf "${O:?}"
		mkdir -p "$O/Source/TheaterCommand"
		cp -r "$S/Campaign" "$O/Source/TheaterCommand/Campaign"
		plant "$S/Campaign/CampaignMapActor.cpp" "$O/Source/TheaterCommand/Campaign/CampaignMapActor.cpp" "$@" || { say "BROKEN  $Name: could not be planted"; return; }
		python3 "$HERE/cut.py" "$O" "$O" "$AFTER/Tools/true_towns" > /dev/null || { say "BROKEN  $Name: could not be cut"; return; }
		compile "$O" "$HERE/towns_proof.cpp" -I"$S"
		[ -f "$O/failed" ] && { say "BROKEN  $Name: did not build"; return; }
		"$CXX" "$O/towns_proof.o" $(ls "$OUT"/obj-after/*.o | grep -v towns_proof.o) -o "$OUT/mistake-$Name" -lpthread || { say "BROKEN  $Name: did not link"; return; }
		# shellcheck disable=SC2086
		"$OUT/mistake-$Name" "$AFTER" $Words > "$OUT/mistake-$Name.out" 2> "$OUT/mistake-$Name.err"
		if grep -q "^PROOF FAILS" "$OUT/mistake-$Name.out"; then
			say "caught  $Name: $(grep -c '^FAULT' "$OUT/mistake-$Name.out") faults, the first: $(grep -m 1 '^FAULT' "$OUT/mistake-$Name.out" | cut -c8-150)"
		else
			say "NOT CAUGHT  $Name: $(tail -1 "$OUT/mistake-$Name.out")"
		fi
		rm -rf "${O:?}/Source"
	}
	mistake paint-left-out-of-the-sum "" "			TownSums::Add(Sum, Each.Colors);
" "" &
	mistake coins-left-out-of-the-sum "" "			TownSums::Add(Sum, Beside.Vertices);
" "" &
	mistake far-form-judged-by-the-near "" "TownFarSquareSums[Index] != FarSums[Index]" "TownSquareSums[Index] != NearSums[Index]" &
	mistake far-sheet-places-left-out "" "			TownSums::Add(Sum, High.Trim);
" "" &
	wait
	mistake material-not-held "-Quick" " || TownSumsTrim.Get() != TownMaterial.Get() || TownSumsPlain.Get() != SceneryMaterial.Get()" "" &
	mistake plain-material-not-held "-Quick" " || TownSumsPlain.Get() != SceneryMaterial.Get()" "" &
	mistake believed-through-a-building-with-it-off "-Quick" "if (!bSquaresKept || TownSumsTrim.Get()" "if (TownSumsTrim.Get()" \
		"	TownSquareSums = MoveTemp(NearSums); // (none with the switch off)
	TownFarSquareSums = MoveTemp(FarSums);" "	if (bSquaresKept) { TownSquareSums = MoveTemp(NearSums); TownFarSquareSums = MoveTemp(FarSums); }" &
	mistake emptied-square-believed "-Quick" "	TownSquareSums = MoveTemp(NearSums); // (none with the switch off)
	TownFarSquareSums = MoveTemp(FarSums);" "	if (!bSquaresKept) { TownSquareSums.Reset(); TownFarSquareSums.Reset(); }
	for (int32 K = 0; K < NearSums.Num(); ++K) { if (TownSquareSums.IsValidIndex(K)) { TownSquareSums[K] = NearSums[K]; TownFarSquareSums[K] = FarSums[K]; } else { TownSquareSums.Add(NearSums[K]); TownFarSquareSums.Add(FarSums[K]); } }" &
	wait
	mistake laid-but-old-sum-kept "-Quick" "	TownSquareSums = MoveTemp(NearSums); // (none with the switch off)
	TownFarSquareSums = MoveTemp(FarSums);" "	if (TownSquareSums.Num() != NearSums.Num()) { TownSquareSums = MoveTemp(NearSums); TownFarSquareSums = MoveTemp(FarSums); }" &
	mistake only-the-first-list-summed "" "			TownSums::Add(Sum, Each.Triangles);
			TownSums::Add(Sum, Each.Normals);
			TownSums::Add(Sum, Each.Trim);
" "" &
	# (and in the sum itself: sum_check must fail)
	mkdir -p "$OUT/obj-sum-mistake"
	sumwrong() { # <name> <file> <old> <new>
		local Name="$1" File="$2"
		mkdir -p "$OUT/obj-sum-mistake/$Name/Campaign"
		cp "$S/Campaign/TownSums.h" "$S/Campaign/TownSums.cpp" "$OUT/obj-sum-mistake/$Name/Campaign/"
		plant "$S/Campaign/$File" "$OUT/obj-sum-mistake/$Name/Campaign/$File" "$3" "$4" || { say "BROKEN  $Name: could not be planted"; return; }
		sum_check "sum-$Name" "$OUT/obj-sum-mistake/$Name" "$OUT/obj-sum-mistake/$Name/Campaign/TownSums.cpp"
		case $? in
			2) say "BROKEN  $Name: did not build" ;;
			0) say "NOT CAUGHT  $Name: $(tail -1 "$OUT/sum-$Name.out")" ;;
			*) say "caught  $Name: $(grep -c '^FAULT' "$OUT/sum-$Name.out") faults, the first: $(grep -m 1 '^FAULT' "$OUT/sum-$Name.out" | cut -c8-150)" ;;
		esac
	}
	sumwrong a-list-s-length-not-summed TownSums.h "		Sum = Of(&Count, sizeof(Count), Sum);
" "" &
	sumwrong a-half-word-taken-and-not-stepped-over TownSums.cpp "		At += 4;
" "" &
	sumwrong the-last-bytes-left-out TownSums.cpp "	for (; At < End; ++At)
	{
		Sum = Turned(Sum ^ (static_cast<uint64>(*At) * Prime5), 11) * Prime1;
	}
" "" &
	wait
	Caught="$(grep -c '^caught' "$Verdicts")"
	Missed="$(grep -c -v '^caught' "$Verdicts")"
	echo "$Caught planted mistakes caught, $Missed not"
	[ "$Missed" = 0 ] && [ "$Caught" -ge 13 ] && echo PASS || { echo FAIL; exit 1; }
	exit 0
fi

sum_check sum_check "$S" "$S/Campaign/TownSums.cpp"
case $? in
	0) say "as it should  the sum: $(tail -1 "$OUT/sum_check.out")" ;;
	2) say "BROKEN: the sum's check did not build"; head -12 "$OUT/sum_check.err" ;;
	*) say "FAULT  the sum: $(tail -1 "$OUT/sum_check.out")"; grep -m 6 "^FAULT" "$OUT/sum_check.out" | tee -a "$Verdicts" ;;
esac

echo "Building the towns as they stand ($AFTER)$([ -n "$BEFORE" ] && echo " and as they stood ($BEFORE)")"
build "$AFTER" after || { say "BROKEN: the sources as they stand did not build"; exit 2; }
if [ -n "$BEFORE" ]; then
	build "$BEFORE" before || { say "BROKEN: the sources from before the switch did not build"; exit 2; }
	grep -q "tc.Speed.TownsChanged" "$BEFORE/Source/TheaterCommand/Campaign/CampaignMapActor.cpp" && say "FAULT  BEFORE has the switch already: give a checkout from before it"
fi

# ---- the maps, side by side
sitting after europe &
[ -n "$BEFORE" ] && sitting before europe.was -Quick &
if [ "$WHAT" != quick ]; then
	sitting after americas -TheaterWorld -Quick &
	sitting after world -TheaterWorld -TheaterFar -Quick &
fi
wait
holds europe 59
[ -n "$BEFORE" ] && asbefore europe
if [ "$WHAT" != quick ]; then
	holds americas 33
	holds world 33
	if [ -n "$BEFORE" ]; then
		sitting before americas.was -TheaterWorld -Quick &
		sitting before world.was -TheaterWorld -TheaterFar -Quick &
		wait
		asbefore americas
		asbefore world
	fi
	# ---- the threads
	build "$AFTER" threads -fsanitize=thread -g || { say "BROKEN: did not build under the thread sanitizer"; exit 2; }
	TSAN_OPTIONS="halt_on_error=0 exitcode=66" sitting threads europe.threads -Quick
	if grep -q "WARNING: ThreadSanitizer" "$OUT/europe.threads.err"; then
		say "FAULT  the thread sanitizer: $(grep -c 'WARNING: ThreadSanitizer' "$OUT/europe.threads.err") warnings"
		grep -m 3 -A 6 "WARNING: ThreadSanitizer" "$OUT/europe.threads.err" | head -24
	else
		holds europe.threads 31
	fi
fi
Faults="$(grep -c -v '^as it should' "$Verdicts")"
echo "$(grep -c '^as it should' "$Verdicts") checks as they should be, $Faults not"
[ "$Faults" = 0 ] && echo PASS || { echo FAIL; exit 1; }
