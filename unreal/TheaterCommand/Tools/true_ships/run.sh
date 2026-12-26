#!/bin/bash
# The campaign map's fleets in the sea battles' own ships (row trueships, tc.Map.TrueShips), their cloud test: see
# true_ships_test.cpp. It builds the game's own models against the stand-ins for the engine in Tools/true_armies.
# Usage: Tools/true_ships/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TRUEARMIES_OUT:-${TMPDIR:-/tmp}/true_armies}"
. "$ROOT/Tools/true_armies/build.sh"
SOURCES=("$HERE/true_ships_test.cpp")
build true_ships_test "$ROOT/Source/TheaterCommand" "$OUT/now"
"$OUT/now/true_ships_test" "$@"
# (and the torn foam of their wakes, the material M_WakeTrue: python3 with numpy and Pillow)
"${PYTHON:-python3}" "$HERE/wake_true_test.py"
