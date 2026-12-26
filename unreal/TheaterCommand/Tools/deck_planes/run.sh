#!/bin/bash
# The aircraft on the decks of the campaign map's ships (tc.Speed.DeckPlanes), its cloud test: see deck_planes_test.cpp. It builds the
# game's own models against the stand-ins for the engine in Tools/true_armies, which came with the armies in the field (the row
# truearmies): on a tree without that folder it says so and goes, with 3.
# Usage: Tools/deck_planes/run.sh [a folder for pictures]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
if [ ! -f "$ROOT/Tools/true_armies/build.sh" ]; then
  echo "Tools/true_armies is not in this tree: nothing was tested"
  exit 3
fi
OUT="${TRUEARMIES_OUT:-${TMPDIR:-/tmp}/true_armies}"
. "$ROOT/Tools/true_armies/build.sh"
SOURCES=("$HERE/deck_planes_test.cpp")
build deck_planes_test "$ROOT/Source/TheaterCommand" "$OUT/now"
"$OUT/now/deck_planes_test" "$@"
