#!/bin/bash
# The cloud's test of the sea against the ships (the row "hullsea"; Battle/HullSea, HullSeaRide, HullWash; Battle/HULL-SEA.md),
# and of the sea closing over one that goes down (the row "sinkfoam"; Battle/SeaClosing; closing_test.cpp).
# No Unreal and no graphics chip. The pictures and the films are Tools/fleet_sea/look's ("hullsea=1").
# Usage: Tools/hull_sea/run.sh [recording.json ...]     (HULL_SEA_OUT: where to build, /tmp/hull_sea by itself)
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${HULL_SEA_OUT:-${TMPDIR:-/tmp}/hull_sea}"
CXX="${CXX:-g++}"
rm -rf "$OUT/o" "$OUT/hull_sea_test"
mkdir -p "$OUT/o"
PARTS=("$HERE/hull_sea_test.cpp")
for F in HullSea HullSeaRide HullWash FleetSpray FleetWake FleetSwell ShipDecks SeaShow ShipGuns SeaFeed AirFeed AirShow AirSky AirShowTroops AirMarks LandJson TheaterFxCore; do
  for D in Battle Effects; do if [ -f "$SRC/$D/$F.cpp" ]; then PARTS+=("$SRC/$D/$F.cpp"); fi; done
done
printf '%s\n' "${PARTS[@]}" | O="$OUT/o" CXX="$CXX" SRC="$SRC" xargs -P "$(nproc)" -I{} bash -c '"$CXX" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$1" -o "$O/$(basename "$1" .cpp).o"' _ {} || { echo "THE BUILD FAILED"; exit 1; }
"$CXX" "$OUT"/o/*.o -lpthread -o "$OUT/hull_sea_test" 2>&1 | head -20; [ -x "$OUT/hull_sea_test" ] || { echo "THE BUILD FAILED"; exit 1; }
mkdir -p "$OUT/c"; rm -f "$OUT"/c/*.o "$OUT/closing_test"
printf '%s\n' "$HERE/closing_test.cpp" "$SRC/Battle/SeaClosing.cpp" "$SRC/Battle/SeaFoam.cpp" | O="$OUT/c" CXX="$CXX" SRC="$SRC" xargs -P "$(nproc)" -I{} bash -c '"$CXX" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$1" -o "$O/$(basename "$1" .cpp).o"' _ {} || { echo "THE BUILD FAILED"; exit 1; }
"$CXX" "$OUT"/c/*.o "$OUT/o/FleetWake.o" "$OUT/o/ShipDecks.o" -lpthread -o "$OUT/closing_test" 2>&1 | head -20; [ -x "$OUT/closing_test" ] || { echo "THE BUILD FAILED"; exit 1; }
if [ $# -gt 0 ]; then BATTLES=("$@"); else BATTLES=("$ROOT"/Content/Data/SeaBattles/*.json "$ROOT"/Tools/sea_show/stand-ins/*.json); fi
rm -f "$OUT"/said-*.txt
{ echo; echo "--source"; echo "--closing"; printf '%s\n' "${BATTLES[@]}"; } | OUT="$OUT" SRC="$SRC" xargs -d '\n' -P "$(nproc)" -I{} bash -c 'case "$1" in "") N=0-ships; "$OUT/hull_sea_test";; --source) N=1-source; "$OUT/hull_sea_test" --source "$SRC";; --closing) N=1-closing; "$OUT/closing_test";; *) N=2-$(basename "$1" .json); "$OUT/hull_sea_test" "$1";; esac > "$OUT/said-$$.part" 2>&1; echo "exit $?" >> "$OUT/said-$$.part"; mv "$OUT/said-$$.part" "$OUT/said-$N.txt"' _ {}
STATUS=0
for F in "$OUT"/said-*.txt; do cat "$F"; [ "$(tail -1 "$F")" = "exit 0" ] || STATUS=1; done
[ "$(ls "$OUT"/said-*.txt | wc -l)" -eq $((${#BATTLES[@]} + 3)) ] || { echo "not every part was run"; STATUS=1; }
[ $STATUS -eq 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $STATUS
