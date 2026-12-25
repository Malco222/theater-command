#!/bin/bash
# The campaign map's armies in the field (release 2: tc.Map.TrueArmies), their cloud test: the game's own army pieces, camps,
# towns, ground and models, compiled against a small stand-in for the engine, with an army in every province of Europe and of
# the whole world, laid out and marched. Then three armies a province. What has not changed is not compiled again.
# Usage: Tools/true_armies/run.sh [a commit]
# With a commit it also builds the pieces as they were there, and says whether they are the same to the last point with the
# switch off. (Before the armies in the field: 2f0e01ce6.)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TRUEARMIES_OUT:-${TMPDIR:-/tmp}/true_armies}"
JOBS="${JOBS:-4}"
CXX="${CXX:-g++}"
FILES=(Battle/AirGrit Battle/AirLooks Battle/Fates Battle/LandKit Battle/LandTeamGun Battle/ModelText Battle/ShipPaintCore Campaign/ArmyPiece
  Campaign/BargainFeed Campaign/BargainLook Campaign/CampaignAircraft Campaign/CampaignCamps Campaign/CampaignClimate Campaign/CampaignFilmLook
  Campaign/CampaignGround Campaign/CampaignMapData Campaign/CampaignMiniatures Campaign/CampaignShips Campaign/CampaignSoldiers
  Campaign/CampaignTerrain Campaign/CampaignTrueArmies Campaign/CampaignUnitTable Campaign/CampaignVehicles Campaign/CampaignWorldRivers
  Campaign/OwnMachines)

# The engine's headers that only forward to the stand-ins.
mkdir -p "$OUT/include"
while read -r NAME TO; do
  mkdir -p "$OUT/include/$(dirname "$NAME")"
  TEXT="#pragma once"
  [ -z "$TO" ] || TEXT="$TEXT"$'\n'"#include \"$TO\""
  [ -f "$OUT/include/$NAME" ] || echo "$TEXT" > "$OUT/include/$NAME"
done < "$HERE/shim/forwards.txt"

fresh() { # <object>: whether nothing it was made from is newer
  [ -f "$1" ] && [ -f "$1.d" ] || return 1
  local FROM
  for FROM in $(sed -e 's/^[^ ]*://' -e 's/\\$//' "$1.d"); do [ "$1" -nt "$FROM" ] || return 1; done
}

compile() { # <source> <object> <flags>: the object stands only if it was made whole
  local FROM="$1" TO="$2"
  shift 2
  # (the stand-ins take liberties that the engine does not: this is no check for warnings)
  $CXX -std=c++20 -O2 -w -fpermissive -fno-access-control -DPROJECT="\"$ROOT/\"" "$@" -MMD -MF "$TO.d" -MT "$TO" -c "$FROM" -o "$TO.part"
  mv "$TO.part" "$TO"
}

build() { # <folder of Source/TheaterCommand> <out folder> <flags>
  local SRC="$1" TO="$2"
  shift 2
  mkdir -p "$TO/cut" "$TO/new"
  python3 "$HERE/cut.py" "$SRC" "$TO/new"
  local ONE
  for ONE in cut_actor.cpp plan.inc; do cmp -s "$TO/new/$ONE" "$TO/cut/$ONE" || cp "$TO/new/$ONE" "$TO/cut/$ONE"; done
  local PATHS=("$HERE/armies_test.cpp" "$HERE/stand_ins.cpp" "$HERE/shim/engine.cpp" "$TO/cut/cut_actor.cpp") OBJECTS=()
  for ONE in "${FILES[@]}"; do
    if [ -f "$SRC/$ONE.cpp" ]; then PATHS+=("$SRC/$ONE.cpp"); fi
  done
  for ONE in "${PATHS[@]}"; do
    local OBJECT="$TO/$(basename "$ONE" .cpp).o"
    OBJECTS+=("$OBJECT")
    if fresh "$OBJECT"; then continue; fi
    while [ "$(jobs -r | wc -l)" -ge "$JOBS" ]; do wait -n || return 1; done
    compile "$ONE" "$OBJECT" "$@" -I"$HERE/shim" -I"$OUT/include" -I"$TO/cut" -I"$SRC" &
  done
  while [ "$(jobs -r | wc -l)" -gt 0 ]; do wait -n || return 1; done
  $CXX "${OBJECTS[@]}" -o "$TO/armies_test" -pthread
}

build "$ROOT/Source/TheaterCommand" "$OUT/now" -DTROOPS

FAILED=0
"$OUT/now/armies_test" -TheaterTrueArmies > "$OUT/europe.txt" 2> /dev/null &
EUROPE=$!
"$OUT/now/armies_test" -TheaterTrueArmies -TheaterWorld -Step=20 > "$OUT/world.txt" 2> /dev/null &
WORLD=$!
"$OUT/now/armies_test" -TheaterTrueArmies -Armies=3 -Step=60 > "$OUT/three.txt" 2> /dev/null &
THREE=$!
wait $EUROPE || FAILED=1
wait $WORLD || FAILED=1
wait $THREE || FAILED=1
for NAME in europe world three; do
  echo "$NAME:"
  sed 's/^/  /' "$OUT/$NAME.txt"
done

if [ $# -gt 0 ]; then
  OLDER="$OUT/at-$(git -C "$ROOT" rev-parse --short "$1")"
  if [ ! -d "$OLDER" ]; then
    mkdir -p "$OLDER"
    git -C "$ROOT" archive "$1" Source/TheaterCommand | tar -x -C "$OLDER"
  fi
  build "$OLDER/Source/TheaterCommand" "$OLDER/was"
  for EACH in 1 3; do
    "$OLDER/was/armies_test" "-Armies=$EACH" > "$OUT/was.txt" 2> /dev/null &
    WAS=$!
    "$OUT/now/armies_test" "-Armies=$EACH" > "$OUT/off.txt" 2> /dev/null
    wait $WAS
    cat "$OUT/off.txt"
    cmp "$OUT/was.txt" "$OUT/off.txt"
  done
  echo "with the switch off every army is the same as at $1, to the last point"
fi
exit $FAILED
