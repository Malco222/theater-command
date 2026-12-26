#!/bin/bash
# Makes again what the film camera knows of the places among a ship's men, after a ship's finest model, her crew's file (Ships/Crew)
# or her men's ways to their stations (Ships/Stations) has changed, or what judges the places. On a cloud machine:
#   Content/Data/SeaAboard.json   at her guns and off her rails (Battle/SeaAboard), about a minute and a half
#   Content/Data/SeaRush.json     as her men run to their guns (Battle/SeaRush), about ten minutes
#
#   Tools/sea_aboard/bake.sh                       writes both
#   Tools/sea_aboard/bake.sh check                 only says whether they are still the same
#   Tools/sea_aboard/bake.sh SeaRush [check]       only the one
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SEA_ABOARD_OUT:-/tmp/sea-aboard}"
mkdir -p "$OUT"
source "$HERE/units.sh"

ONLY=""
CHECK=""
for WORD in "$@"; do
  if [ "$WORD" = check ]; then CHECK=1; else ONLY="$WORD"; fi
done
BAD=0

# Made NAME TOOL HEAD [WITHOUT]: NAME.json of what TOOL says of each ship, under HEAD, of all but those whose names begin with WITHOUT
Made() {
  if [ -n "$ONLY" ] && [ "$ONLY" != "$1" ]; then return; fi
  Build "$HERE/$2.cpp" "$OUT/$2"
  mkdir -p "$OUT/$1"
  rm -f "$OUT/$1"/*.txt
  ls "$ROOT/Content/Models/Ships/Crew" | sed 's/\.json$//' | { if [ -n "${4:-}" ]; then grep -v "^$4"; else cat; fi; } | xargs -P "$(nproc)" -I{} sh -c "nice -n 10 '$OUT/$2' '$ROOT/Content/Models/Ships' {} > '$OUT/$1/{}.txt'"
  {
    printf '%s, "ships": {\n' "$3"
    FIRST=1
    for ONE in "$OUT/$1"/*.txt; do
      if [ "$FIRST" = 0 ]; then printf ',\n'; fi
      FIRST=0
      cat "$ONE"
    done
    printf '\n}}\n'
  } > "$OUT/$1.json"
  if [ -n "$CHECK" ]; then
    if cmp "$OUT/$1.json" "$ROOT/Content/Data/$1.json"; then echo "Content/Data/$1.json is of today's ships"; else BAD=1; fi
  else
    cp "$OUT/$1.json" "$ROOT/Content/Data/$1.json"
    ls -l "$ROOT/Content/Data/$1.json"
  fi
}

Made SeaAboard bake '{"about": "For each light gun the places for the film camera worth standing at: which, how many of its men'"'"'s faces it shows, what the picture is worth in hundredths; and so off her rails, port and starboard, where her men gather to leave her. Made by Tools/sea_aboard/bake.sh, read by Battle/SeaAboard", "places": 192'
Made SeaRush rush_bake '{"about": "Where the film camera can stand on a ship as her men run to their guns: the place in her own frame, the way it looks, what it was worth in hundredths with her men at ease and with them running, and how far off her steel is every way it can look, one character a cell. Made by Tools/sea_aboard/bake.sh, read by Battle/SeaRush", "wide": 36, "tall": 16' Submarine # (nobody runs on a submarine's deck: her few men come up out of the tower)
exit "$BAD"
