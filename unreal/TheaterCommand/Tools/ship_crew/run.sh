#!/bin/bash
# The ships' crews without the engine (the row "deckcrew"; Battle/DECK-CREW.md):
#   stations              every ship's crew file is what her near form gives today (else run: stations FINE CREW)
#   ways                  and every ship's stations file, the men's ways to their posts, too (else run: ways FINE CREW STATIONS;
#                         with the first compiler only, half a minute)
#   ship_crew_test        every man of every ship through a battle, a hit, a fire and her loss (ShipCrewCore, ShipCrewMen), and
#                         nobody at a rail with her steel through him (steel.h)
#   ship_crew_fleet_test  which men are drawn and how finely, for ships far and near (ShipCrewFleet)
#   battle_stations_test  off duty, the gong, the run to the posts: every man of every ship (ShipCrewStations, rows
#                         "crewstations" and "flyCrewStations")
#   ship_crew_cloth_test  the men near the eye in cloth: every navy's dressed sailor in every pose, who is drawn so (ShipCrewCloth)
#   deck_eye_test         his camera close beside every ship's deck: never in her steel, never a jolt, men in the picture (SeaDeckEye)
#   crew_show_test        the sea show's men in the water leave each lost ship on the side her crew gather at (SeaShow)
# All with g++ and clang++, the ships in three parts at once; and once more, on five ships of five kinds, with
# g++'s address and undefined-behaviour checkers. Prints each run's last lines; about five minutes on four cores.
# Usage: Tools/ship_crew/run.sh   (SHIP_CREW_OUT names the build folder; SHIP_CREW_COMPILERS="g++ clang++" by default)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_CREW_OUT:-${TMPDIR:-/tmp}/ship_crew}"
mkdir -p "$OUT"
cd "$ROOT"
rm -rf "$OUT/ways"
FINE=Content/Models/Ships/Fine
B="$SRC/Battle"
# (what the tests share is compiled once; the sailor's body and his navies' dress are the land soldier's reader and SeaSailors')
SHARED=(ShipDecks ShipFineCore ShipPaintCore LandJson ShipCrewCore ShipCrewStations ShipCrewMen ShipCrewFleet ShipCrewCloth)
SHARED+=(SeaSailors LandMen LandHands LandTeamGun LandKit LandFeed Fates ShipGunMounts SeaDeckEye)
SHOW=("$B/SeaShow.cpp" "$B/ShipGuns.cpp" "$B/SeaFeed.cpp" "$B/AirFeed.cpp" "$B/AirShow.cpp" "$B/AirShowTroops.cpp" "$B/AirMarks.cpp" "$B/AirSky.cpp" "$SRC/Effects/TheaterFxCore.cpp")
FLAGS=(-std=c++20 -Wall -Wextra -Wshadow -Werror "-I$SRC")
NAMES=()
for F in "$FINE"/*.near.shp; do NAMES+=("$(basename "$F" .near.shp)"); done
STATUS=0
Wait() { local JOB; for JOB in "$@"; do wait "$JOB" || STATUS=1; done; }
# The tests named after the first words, each NAME=SOURCE, on what they share: Build FOLDER COMPILER FLAGS -- NAME=SOURCE...
Build()
{
  local INTO="$1" T; shift
  local WITH=()
  while [ "$1" != "--" ]; do WITH+=("$1"); shift; done
  shift
  rm -rf "$INTO" && mkdir -p "$INTO"
  printf '%s\n' "${SHARED[@]}" | xargs -P4 -I{} "${WITH[@]}" -c "$B/{}.cpp" -o "$INTO/{}.o" || return 1
  local JOBS=()
  for T in "$@"; do "${WITH[@]}" "$HERE/${T#*=}.cpp" "$INTO"/*.o -lz -lpthread -o "$INTO/${T%%=*}" & JOBS+=($!); done
  Wait "${JOBS[@]}"
  [ "$STATUS" -eq 0 ]
}
# One test over every ship, in three parts at once.
Each()
{
  printf '%s\n' "${NAMES[@]}" | xargs -P3 -n15 "$1" "$FINE" > "$1.txt" 2>&1 || STATUS=1
  grep -E "WRONG|held$" "$1.txt" || true
}
for CXX in ${SHIP_CREW_COMPILERS:-g++ clang++}; do
  BIN="$OUT/$CXX"
  $CXX "${FLAGS[@]}" -O2 "$HERE/crew_show_test.cpp" "${SHOW[@]}" -o "$OUT/show_$CXX" & SHOWS=$!
  Build "$BIN" $CXX "${FLAGS[@]}" -O2 -- crew=ship_crew_test fleet=ship_crew_fleet_test gong=battle_stations_test cloth=ship_crew_cloth_test eye=deck_eye_test \
    stations=stations ways=ways || { echo "ship_crew: does not build with $CXX"; exit 1; }
  Wait "$SHOWS"
  [ "$STATUS" -eq 0 ] || { echo "ship_crew: does not build with $CXX"; exit 1; }
  echo "== stations, $CXX"
  rm -rf "$OUT/stations" && mkdir -p "$OUT/stations"
  printf '%s\n' "${NAMES[@]}" | xargs -P4 -n3 "$BIN/stations" "$FINE" "$OUT/stations" > "$OUT/stations.txt" || STATUS=1
  if diff -rq "$OUT/stations" Content/Models/Ships/Crew; then echo "  ${#NAMES[@]} ships, every crew file as her near form gives it"; else echo "  FAIL a crew file is not her near form's"; STATUS=1; fi
  if [ ! -d "$OUT/ways" ]; then
    echo "== ways, $CXX"
    mkdir -p "$OUT/ways"
    printf '%s\n' "${NAMES[@]}" | xargs -P4 -n1 "$BIN/ways" "$FINE" Content/Models/Ships/Crew "$OUT/ways" > "$OUT/ways.txt" || STATUS=1
    if diff -rq "$OUT/ways" Content/Models/Ships/Stations; then echo "  ${#NAMES[@]} ships, every stations file as her near form and her crew file give it"; else echo "  FAIL a stations file is not her near form's"; STATUS=1; fi
  fi
  echo "== ship_crew_test, $CXX"
  Each "$BIN/crew"
  echo "== ship_crew_fleet_test, $CXX"
  Each "$BIN/fleet"
  echo "== battle_stations_test, $CXX"
  Each "$BIN/gong"
  echo "== ship_crew_cloth_test, $CXX"
  "$BIN/cloth" Content/Models/Soldiers || STATUS=1
  echo "== deck_eye_test, $CXX"
  Each "$BIN/eye"
  echo "== crew_show_test, $CXX"
  printf '%s\n' Content/Data/SeaBattles/*.json | xargs -P3 -n1 "$OUT/show_$CXX" || STATUS=1
done
if [ "${SHIP_CREW_CHECKERS:-1}" = 1 ]; then
  echo "== with the address checker, five ships"
  BIN="$OUT/checked"
  FEW=(Destroyer_USA Submarine Freighter Akagi Battleship_UK)
  Build "$BIN" g++ "${FLAGS[@]}" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -- crew=ship_crew_test fleet=ship_crew_fleet_test \
    gong=battle_stations_test cloth=ship_crew_cloth_test eye=deck_eye_test || { echo "ship_crew: does not build with the checkers"; exit 1; }
  for T in crew fleet gong eye; do
    printf '%s\n' "${FEW[@]}" | xargs -P3 -n2 "$BIN/$T" "$FINE" > "$BIN/$T.txt" 2>&1 || { STATUS=1; tail -n 20 "$BIN/$T.txt"; }
    grep -E "WRONG|held$" "$BIN/$T.txt" || true
  done
  "$BIN/cloth" Content/Models/Soldiers || STATUS=1
fi
if [ "$STATUS" -eq 0 ]; then echo "ship_crew: all passed, in $OUT"; else echo "ship_crew: FAILED, in $OUT"; fi
exit $STATUS
