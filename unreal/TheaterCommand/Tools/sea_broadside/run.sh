#!/bin/bash
# A broadside true to life: the cloud test (broadside_test.cpp says what it holds). The game's own core, effects kit, recipe
# and sea show, no engine, built with g++ and with clang++ under the strict flags.
#
#     Tools/sea_broadside/run.sh [out folder]          (default ${TMPDIR:-/tmp}/sea_broadside)
#
# SEA_BROADSIDE_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/sea_broadside}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror"
PARTS=(Battle/SeaShow Battle/ShipGuns Battle/SeaFeed Battle/AirFeed Battle/AirShow Battle/AirShowTroops Battle/AirMarks Battle/AirSky Battle/LandJson Effects/TheaterFxCore)
shopt -s nullglob
RECORDINGS=("$ROOT"/Content/Data/SeaBattles/*.json "$ROOT"/Tools/sea_show/stand-ins/*.json "$ROOT"/Tools/sea_show/recordings/*.json "$ROOT"/Tools/sea_show/recordings/own-water-r2/*.json)
shopt -u nullglob
STATUS=0
for CXX in ${SEA_BROADSIDE_ONE:-g++ clang++}; do
  if ! command -v "$CXX" > /dev/null 2>&1; then echo "no $CXX here: skipped"; continue; fi
  NAME="$(basename "$CXX")"
  OBJECTS=()
  # (each file by itself, the kit, the long one, beside the rest)
  nice -n 10 $CXX $FLAGS -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/${NAME}_TheaterFxCore.o" &
  KIT=$!
  for PART in "${PARTS[@]}"; do
    OBJECT="$OUT/${NAME}_$(basename "$PART").o"
    OBJECTS+=("$OBJECT")
    [ "$PART" = Effects/TheaterFxCore ] || nice -n 10 $CXX $FLAGS -I"$SRC" -c "$SRC/$PART.cpp" -o "$OBJECT"
  done
  nice -n 10 $CXX $FLAGS -I"$SRC" -c "$HERE/broadside_test.cpp" -o "$OUT/${NAME}_test.o"
  wait "$KIT"
  $CXX "${OBJECTS[@]}" "$OUT/${NAME}_test.o" -o "$OUT/broadside_test_$NAME"
  echo "== broadside_test, $NAME"
  nice -n 10 "$OUT/broadside_test_$NAME" "$ROOT" "${RECORDINGS[@]}" || STATUS=1
done
exit $STATUS
