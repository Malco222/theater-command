#!/bin/bash
# Makes Content/Data/SeaAboard.json again (Battle/SeaAboard.h says what it is): after a ship's finest model or her crew's file has
# changed. A cloud machine, about a minute and a half.
#
#   Tools/sea_aboard/bake.sh            writes the file
#   Tools/sea_aboard/bake.sh check      only says whether it is still the same
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SEA_ABOARD_OUT:-/tmp/sea-aboard}"
mkdir -p "$OUT/ships"
source "$HERE/units.sh"
Build "$HERE/bake.cpp" "$OUT/bake"
rm -f "$OUT"/ships/*.txt
ls "$ROOT/Content/Models/Ships/Crew" | sed 's/\.json$//' | xargs -P "$(nproc)" -I{} sh -c "nice -n 10 '$OUT/bake' '$ROOT/Content/Models/Ships' {} > '$OUT/ships/{}.txt'"
{
  printf '{"about": "For each light gun the places for the film camera worth standing at: which, how many of its men'"'"'s faces it shows, what the picture is worth in hundredths; and so off her rails, port and starboard, where her men gather to leave her. Made by Tools/sea_aboard/bake.sh, read by Battle/SeaAboard", "places": 192, "ships": {\n'
  FIRST=1
  for ONE in "$OUT"/ships/*.txt; do
    if [ "$FIRST" = 0 ]; then printf ',\n'; fi
    FIRST=0
    cat "$ONE"
  done
  printf '\n}}\n'
} > "$OUT/SeaAboard.json"
if [ "${1:-}" = check ]; then
  cmp "$OUT/SeaAboard.json" "$ROOT/Content/Data/SeaAboard.json" && echo "Content/Data/SeaAboard.json is of today's ships"
else
  cp "$OUT/SeaAboard.json" "$ROOT/Content/Data/SeaAboard.json"
  ls -l "$ROOT/Content/Data/SeaAboard.json"
fi
