# Shared by true_armies/run.sh and pieces_spread/run.sh: the game's own army pieces, camps, towns, ground and models, compiled
# against the stand-ins for the engine in this folder. Wants HERE, ROOT and OUT; gives build.
ARMIES="$ROOT/Tools/true_armies"
JOBS="${JOBS:-4}"
CXX="${CXX:-g++}"
FILES=(Battle/AirGrit Battle/AirLooks Battle/CardShip Battle/Fates Battle/LandKit Battle/LandTeamGun Battle/ModelText Battle/ShipPaintCore Campaign/ArmyPiece
  Campaign/BargainFeed Campaign/BargainLook Campaign/CampaignAircraft Campaign/CampaignCamps Campaign/CampaignClimate Campaign/CampaignFilmLook
  Campaign/CampaignGround Campaign/CampaignMapData Campaign/CampaignMiniatures Campaign/CampaignShips Campaign/CampaignSoldiers
  Campaign/CampaignTerrain Campaign/CampaignTrueArmies Campaign/CampaignTrueShips Campaign/CampaignUnitTable Campaign/CampaignVehicles Campaign/CampaignWorldRivers
  Campaign/OwnMachines)

# The engine's headers that only forward to the stand-ins.
mkdir -p "$OUT/include"
while read -r NAME TO; do
  mkdir -p "$OUT/include/$(dirname "$NAME")"
  TEXT="#pragma once"
  [ -z "$TO" ] || TEXT="$TEXT"$'\n'"#include \"$TO\""
  [ -f "$OUT/include/$NAME" ] || echo "$TEXT" > "$OUT/include/$NAME"
done < "$ARMIES/shim/forwards.txt"

fresh() { # <object>: whether it was made from this copy of the game, and nothing it was made from is newer
  [ -f "$1" ] && [ -f "$1.d" ] && grep -qF "$ROOT/" "$1.d" || return 1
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

build() { # <program> <folder of Source/TheaterCommand> <out folder> <flags>: with the program's own sources in SOURCES
  local PROGRAM="$1" SRC="$2" TO="$3"
  shift 3
  mkdir -p "$TO/cut" "$TO/new"
  python3 "$ARMIES/cut.py" "$SRC" "$TO/new"
  local ONE
  for ONE in cut_actor.cpp plan.inc; do cmp -s "$TO/new/$ONE" "$TO/cut/$ONE" || cp "$TO/new/$ONE" "$TO/cut/$ONE"; done
  local PATHS=("$ARMIES/stand_ins.cpp" "$ARMIES/shim/engine.cpp" "$TO/cut/cut_actor.cpp" "${SOURCES[@]}") OBJECTS=()
  for ONE in "${FILES[@]}"; do
    if [ -f "$SRC/$ONE.cpp" ]; then PATHS+=("$SRC/$ONE.cpp"); fi
  done
  for ONE in "${PATHS[@]}"; do
    local OBJECT="$TO/$(basename "$ONE" .cpp).o"
    OBJECTS+=("$OBJECT")
    if fresh "$OBJECT"; then continue; fi
    while [ "$(jobs -r | wc -l)" -ge "$JOBS" ]; do wait -n || return 1; done
    compile "$ONE" "$OBJECT" "$@" -I"$ARMIES/shim" -I"$OUT/include" -I"$TO/cut" -I"$SRC" &
  done
  while [ "$(jobs -r | wc -l)" -gt 0 ]; do wait -n || return 1; done
  for ONE in "${OBJECTS[@]}"; do [ -f "$ONE" ] || return 1; done
  $CXX "${OBJECTS[@]}" -o "$TO/$PROGRAM" -pthread
}

older() { # <commit>: its Source/TheaterCommand laid out in a folder of its own, whose name it says
  local OLDER="$OUT/at-$(git -C "$ROOT" rev-parse --short "$1")"
  if [ ! -d "$OLDER" ]; then
    mkdir -p "$OLDER"
    git -C "$ROOT" archive "$1" Source/TheaterCommand | tar -x -C "$OLDER"
  fi
  echo "$OLDER"
}
