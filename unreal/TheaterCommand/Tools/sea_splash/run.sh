#!/bin/bash
# The columns of water of a sea battle as moving pictures: the cloud test (sea_splash_test.cpp says what it holds). The effects
# kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags and -ffp-contract=off
# (the Mac's Unreal toolchain passes it), run with the game's recipes; and M_SeaFilm's text by a shader compiler.
#
#     Tools/sea_splash/run.sh [out folder]          (default ${TMPDIR:-/tmp}/sea_splash)
#
# SEA_SPLASH_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPES="$ROOT/Content/Effects/battle-fx"
OUT="${1:-${TMPDIR:-/tmp}/sea_splash}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Werror"
PARTS=(Battle/SeaShow Battle/ShipGuns Battle/SeaFeed Battle/AirFeed Battle/AirShow Battle/AirShowTroops Battle/AirMarks Battle/AirSky Battle/LandJson)
shopt -s nullglob
RECORDINGS=("$ROOT"/Content/Data/SeaBattles/*.json "$ROOT"/Tools/sea_show/stand-ins/*.json "$ROOT"/Tools/sea_show/recordings/*.json "$ROOT"/Tools/sea_show/recordings/own-water-r2/*.json)
shopt -u nullglob

One() {
  local CXX="$1" NAME PART OBJECTS=()
  NAME="$(basename "$CXX")"
  # (each file by itself, at once: the kit is the long one)
  nice -n 10 $CXX $FLAGS -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/${NAME}_core.o" &
  local CORE=$!
  for PART in "${PARTS[@]}"; do
    OBJECTS+=("$OUT/${NAME}_$(basename "$PART").o")
    nice -n 10 $CXX $FLAGS -I"$SRC" -c "$SRC/$PART.cpp" -o "$OUT/${NAME}_$(basename "$PART").o"
  done
  nice -n 10 $CXX $FLAGS -I"$SRC" -c "$HERE/sea_splash_test.cpp" -o "$OUT/${NAME}_test.o"
  wait "$CORE"
  $CXX "$OUT/${NAME}_core.o" "${OBJECTS[@]}" "$OUT/${NAME}_test.o" -o "$OUT/sea_splash_$NAME"
  nice -n 10 "$OUT/sea_splash_$NAME" "$RECIPES.json" "$RECIPES-sea-splashes.json" "$RECIPES-sea-torpedo.json" "${RECORDINGS[@]}"
}

STATUS=0
NAMES=()
JOBS=()
for CXX in ${SEA_SPLASH_ONE:-g++ clang++}; do
  if ! command -v "$CXX" > /dev/null 2>&1; then echo "no $CXX here: skipped"; continue; fi
  One "$CXX" > "$OUT/$(basename "$CXX").txt" 2>&1 &
  JOBS+=($!)
  NAMES+=("$(basename "$CXX")")
done
for I in "${!JOBS[@]}"; do
  wait "${JOBS[$I]}" || STATUS=1
  echo "== sea_splash_test, ${NAMES[$I]}"
  cat "$OUT/${NAMES[$I]}.txt"
done
if command -v glslangValidator > /dev/null 2>&1; then
  python3 "$HERE/../battle_fire/chip_check.py" sea || STATUS=1
  python3 "$HERE/../battle_fire/chip_check.py" touch || STATUS=1
else
  echo "no glslangValidator here: the shader is not compiled"
fi
if [ "$STATUS" -eq 0 ]; then echo "sea_splash: all passed, in $OUT"; else echo "sea_splash: FAILED, in $OUT"; fi
exit $STATUS
