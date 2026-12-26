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
. "$HERE/build.sh"
SOURCES=("$HERE/armies_test.cpp")

build armies_test "$ROOT/Source/TheaterCommand" "$OUT/now" -DTROOPS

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
  OLDER="$(older "$1")"
  build armies_test "$OLDER/Source/TheaterCommand" "$OLDER/was"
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
