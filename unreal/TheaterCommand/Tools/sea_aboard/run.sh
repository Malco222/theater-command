#!/bin/bash
# The film camera among a ship's men (Battle/SeaAboard): the cloud test. Every light gun and both rails of every finer ship, the
# places held to her finest model triangle by triangle. Whole battles filmed with them: Tools/sea_director/run.sh.
#
#   Tools/sea_aboard/run.sh        (about a minute; the baked file made again and compared: bake.sh check)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SEA_ABOARD_OUT:-/tmp/sea-aboard}"
mkdir -p "$OUT"
source "$HERE/units.sh"
Build "$HERE/aboard_test.cpp" "$OUT/aboard_test"
# (the biggest ships are spread over the four runs)
SHIPS=($(ls "$ROOT/Content/Models/Ships/Crew" | sed 's/\.json$//'))
BAD=0
for K in 0 1 2 3; do
  MINE=()
  for ((I = K; I < ${#SHIPS[@]}; I += 4)); do MINE+=("${SHIPS[$I]}"); done
  nice -n 10 "$OUT/aboard_test" "$ROOT/Content/Models/Ships" "${MINE[@]}" > "$OUT/test-$K.txt" &
  JOBS[$K]=$!
done
for K in 0 1 2 3; do wait "${JOBS[$K]}" || BAD=1; done
cat "$OUT"/test-[0-3].txt
exit "$BAD"
