#!/bin/bash
# The checks of the crews who bail out (release 2, 25 December 2026; AIR-SCENE.md item 176): air_bail_test flies recorded
# battles with AirShow::Show::SetBail off and on, once with each compiler. What it holds is told at its head.
#   Tools/air_bail/run.sh [recording.json ...]     (without any: Bremen, Midway and Oahu)
#   CXX: the first compiler (g++); AIR_BAIL_OUT: where the programs and their words go (a new folder under TMPDIR)
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_BAIL_OUT:-$(mktemp -d "${TMPDIR:-/tmp}/air_bail.XXXXXX")}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
[ $# -gt 0 ] || set -- "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$ROOT/Content/Data/AirBattles/midway-fleet.json" "$ROOT/Content/Data/AirBattles/oahu.json"

one()
{
	local C="$1"; shift
	local W="$OUT/$(basename "$C")"
	mkdir -p "$W"
	if ! "$C" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/air_bail_test.cpp" \
		"$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" \
		"$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" -o "$W/air_bail_test"; then
		echo "FAIL: air_bail_test does not build with $C"
		return 1
	fi
	if "$W/air_bail_test" "$SRC" "$@" > "$W/air_bail_test.txt"; then
		echo "pass: crews who bail out leave by their own hatches, clear of her, as many as the battle lets out, each under a full canopy on its moment ($C)"
	else
		echo "FAIL: crews who bail out ($C; $W/air_bail_test.txt):"
		grep "FAIL" "$W/air_bail_test.txt"
		return 1
	fi
}

# (side by side: they share nothing)
PIDS=()
for C in "$CXX" clang++; do
	command -v "$C" > /dev/null 2>&1 || continue
	one "$C" "$@" &
	PIDS+=($!)
done
STATUS=0
for P in "${PIDS[@]}"; do wait "$P" || STATUS=1; done
exit $STATUS
