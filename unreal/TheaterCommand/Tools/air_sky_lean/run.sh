#!/bin/bash
# The cloud test of the air battle's clouds painted once and drawn only where there are puffs (tc.Speed.AirSkyOnce and
# tc.Speed.AirSkyTrim, Battle/AirBattleSkyLean.cpp): the game's own AirSky and the text the graphics chip runs, no engine.
# Usage: Tools/air_sky_lean/run.sh [recording.json ...]  (default: every recording). About three minutes to build, half a
# minute to run. What it holds stands at the top of air_sky_lean_test.cpp.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SKY_LEAN_OUT:-${TMPDIR:-/tmp}/air_sky_lean}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -I"$ROOT/Tools/air_show" \
  "$HERE/air_sky_lean_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_sky_lean_test"
if [ "$#" -eq 0 ]; then set -- "$ROOT"/Content/Data/AirBattles/*.json; fi
"$OUT/air_sky_lean_test" "$@"
