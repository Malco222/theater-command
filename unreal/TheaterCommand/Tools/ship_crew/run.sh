#!/bin/bash
# The ships' crews without the engine (the row "deckcrew"; Battle/DECK-CREW.md):
#   stations              every ship's crew file is what her near form gives today (else run: stations FINE CREW)
#   ship_crew_test        every man of every ship through a battle, a hit, a fire and her loss (ShipCrewCore, ShipCrewMen), and
#                         nobody at a rail with her steel through him (steel.h)
#   ship_crew_fleet_test  which men are drawn and how finely, for ships far and near (ShipCrewFleet)
#   ship_crew_cloth_test  the men near the eye in cloth: every navy's dressed sailor in every pose, who is drawn so (ShipCrewCloth)
#   deck_eye_test         his camera close beside every ship's deck: never in her steel, never a jolt, men in the picture (SeaDeckEye)
#   crew_show_test        the sea show's men in the water leave each lost ship on the side her crew gather at (SeaShow)
# All with g++ and clang++, the ships in three parts at once; and once more, on five ships of five kinds, with
# g++'s address and undefined-behaviour checkers. Prints each run's last lines; about three minutes on four cores.
# Usage: Tools/ship_crew/run.sh   (SHIP_CREW_OUT names the build folder; SHIP_CREW_COMPILERS="g++ clang++" by default)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_CREW_OUT:-${TMPDIR:-/tmp}/ship_crew}"
mkdir -p "$OUT"
cd "$ROOT"
FINE=Content/Models/Ships/Fine
B="$SRC/Battle"
SHIP=("$B/ShipDecks.cpp" "$B/ShipFineCore.cpp" "$B/ShipPaintCore.cpp" "$B/LandJson.cpp")
MEN=("$B/ShipCrewCore.cpp" "$B/ShipCrewMen.cpp" "$B/ShipCrewFleet.cpp" "$B/ShipCrewCloth.cpp")
# (the sailor's body and his navies' dress are the land soldier's reader and SeaSailors')
MEN+=("$B/SeaSailors.cpp" "$B/LandMen.cpp" "$B/LandHands.cpp" "$B/LandTeamGun.cpp" "$B/LandKit.cpp" "$B/LandFeed.cpp" "$B/Fates.cpp")
SHOW=("$B/SeaShow.cpp" "$B/ShipGuns.cpp" "$B/SeaFeed.cpp" "$B/AirFeed.cpp" "$B/AirShow.cpp" "$B/AirShowTroops.cpp" "$B/AirMarks.cpp" "$B/AirSky.cpp" "$SRC/Effects/TheaterFxCore.cpp")
FLAGS=(-std=c++20 -Wall -Wextra -Wshadow -Werror "-I$SRC")
NAMES=()
for F in "$FINE"/*.near.shp; do NAMES+=("$(basename "$F" .near.shp)"); done
STATUS=0
Wait() { local JOB; for JOB in "$@"; do wait "$JOB" || STATUS=1; done; }
# One test over every ship, in three parts at once.
Each()
{
  printf '%s\n' "${NAMES[@]}" | xargs -P3 -n15 "$1" "$FINE" > "$1.txt" 2>&1 || STATUS=1
  grep -E "WRONG|held$" "$1.txt" || true
}
for CXX in ${SHIP_CREW_COMPILERS:-g++ clang++}; do
  JOBS=()
  $CXX "${FLAGS[@]}" -O2 "$HERE/ship_crew_test.cpp" "$B/ShipGunMounts.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/crew_$CXX" & JOBS+=($!)
  $CXX "${FLAGS[@]}" -O2 "$HERE/ship_crew_fleet_test.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/fleet_$CXX" & JOBS+=($!)
  $CXX "${FLAGS[@]}" -O2 "$HERE/ship_crew_cloth_test.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/cloth_$CXX" & JOBS+=($!)
  $CXX "${FLAGS[@]}" -O2 "$HERE/deck_eye_test.cpp" "$B/SeaDeckEye.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/eye_$CXX" & JOBS+=($!)
  $CXX "${FLAGS[@]}" -O2 "$HERE/crew_show_test.cpp" "${SHOW[@]}" -o "$OUT/show_$CXX" & JOBS+=($!)
  $CXX "${FLAGS[@]}" -O2 "$HERE/stations.cpp" "$B/ShipGunMounts.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/stations_$CXX" & JOBS+=($!)
  Wait "${JOBS[@]}"
  [ "$STATUS" -eq 0 ] || { echo "ship_crew: does not build with $CXX"; exit 1; }
  echo "== stations, $CXX"
  rm -rf "$OUT/stations" && mkdir -p "$OUT/stations"
  printf '%s\n' "${NAMES[@]}" | xargs -P4 -n3 "$OUT/stations_$CXX" "$FINE" "$OUT/stations" > "$OUT/stations.txt" || STATUS=1
  if diff -rq "$OUT/stations" Content/Models/Ships/Crew; then echo "  ${#NAMES[@]} ships, every crew file as her near form gives it"; else echo "  FAIL a crew file is not her near form's"; STATUS=1; fi
  echo "== ship_crew_test, $CXX"
  Each "$OUT/crew_$CXX"
  echo "== ship_crew_fleet_test, $CXX"
  Each "$OUT/fleet_$CXX"
  echo "== ship_crew_cloth_test, $CXX"
  "$OUT/cloth_$CXX" Content/Models/Soldiers || STATUS=1
  echo "== deck_eye_test, $CXX"
  Each "$OUT/eye_$CXX"
  echo "== crew_show_test, $CXX"
  printf '%s\n' Content/Data/SeaBattles/*.json | xargs -P3 -n1 "$OUT/show_$CXX" || STATUS=1
done
if [ "${SHIP_CREW_CHECKERS:-1}" = 1 ]; then
  echo "== with the address checker, five ships"
  CHECK=(g++ "${FLAGS[@]}" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all)
  FEW=(Destroyer_USA Submarine Freighter Akagi Battleship_UK)
  JOBS=()
  "${CHECK[@]}" "$HERE/ship_crew_test.cpp" "$B/ShipGunMounts.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/crew_checked" & JOBS+=($!)
  "${CHECK[@]}" "$HERE/ship_crew_fleet_test.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/fleet_checked" & JOBS+=($!)
  "${CHECK[@]}" "$HERE/ship_crew_cloth_test.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/cloth_checked" & JOBS+=($!)
  "${CHECK[@]}" "$HERE/deck_eye_test.cpp" "$B/SeaDeckEye.cpp" "${MEN[@]}" "${SHIP[@]}" -lz -lpthread -o "$OUT/eye_checked" & JOBS+=($!)
  Wait "${JOBS[@]}"
  for T in crew fleet eye; do
    printf '%s\n' "${FEW[@]}" | xargs -P3 -n2 "$OUT/${T}_checked" "$FINE" > "$OUT/${T}_checked.txt" 2>&1 || { STATUS=1; tail -n 20 "$OUT/${T}_checked.txt"; }
    grep -E "WRONG|held$" "$OUT/${T}_checked.txt" || true
  done
  "$OUT/cloth_checked" Content/Models/Soldiers || STATUS=1
fi
if [ "$STATUS" -eq 0 ]; then echo "ship_crew: all passed, in $OUT"; else echo "ship_crew: FAILED, in $OUT"; fi
exit $STATUS
