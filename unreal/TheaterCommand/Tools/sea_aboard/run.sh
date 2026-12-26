#!/bin/bash
# The film camera among a ship's men (Battle/SeaAboard) and the opening film (Battle/SeaOpening): the cloud test. Every light gun
# and both rails of every finer ship, the places held to her finest model triangle by triangle; the opening filmed five times
# aboard each; and 28 whole battles of the game's own rules from their opening card to the first gun, looked at, cut short
# by a key and by his hand on the camera, and with the row off. Whole battles filmed after that: Tools/sea_director/run.sh.
#
#   Tools/sea_aboard/run.sh        (about two minutes; the baked files made again and compared: bake.sh check)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SEA_ABOARD_OUT:-/tmp/sea-aboard}"
mkdir -p "$OUT"
source "$HERE/units.sh"
for TOOL in aboard_test opening_test battle_test; do Build "$HERE/$TOOL.cpp" "$OUT/$TOOL"; done
# (the biggest ships are spread over the four runs)
SHIPS=($(ls "$ROOT/Content/Models/Ships/Crew" | sed 's/\.json$//'))
BAD=0
for TOOL in aboard_test opening_test; do
  for K in 0 1 2 3; do
    MINE=()
    for ((I = K; I < ${#SHIPS[@]}; I += 4)); do MINE+=("${SHIPS[$I]}"); done
    nice -n 10 "$OUT/$TOOL" "$ROOT/Content/Models/Ships" "${MINE[@]}" > "$OUT/$TOOL-$K.txt" &
    JOBS[$K]=$!
  done
  for K in 0 1 2 3; do wait "${JOBS[$K]}" || BAD=1; done
  cat "$OUT/$TOOL"-[0-3].txt
done
# Whole battles: place, size, his side, seed, his navy, theirs, and what he does while the film runs; four of them by night.
BATTLES=(
  "0 0 att 7 UK GER film" "2 1 att 3 USA JAP film" "1 2 def 5 UK ITA film" "4 0 att 11 JAP USA film" "6 3 def 14 GER UK film"
  "3 1 att 8 ITA UK film" "5 2 att 21 USA JAP film" "0 3 def 33 UK GER film" "1 2 att 22 FRA ITA film" "6 1 att 10 GER FRA film"
  "3 3 def 21 UK GER film" "2 0 att 4 USA JAP film" "5 2 def 9 GER UK film" "0 1 att 6 USA JAP film" "0 2 att 26 ITA FRA film"
  "2 2 def 31 SOV GER film" "2 1 att 3 USA JAP key" "4 0 att 11 JAP USA key" "5 2 att 21 USA JAP hand" "0 0 att 7 UK GER hand"
  "2 1 att 3 USA JAP off" "4 0 att 11 JAP USA off" "5 2 att 21 USA JAP off" "2 2 def 31 SOV GER off"
  "0 0 att 7 UK GER film night" "3 1 def 4 USA JAP film night" "5 2 att 11 GER UK film night" "3 1 def 4 USA JAP key night"
)
printf '%s\n' "${BATTLES[@]}" | xargs -P 4 -I{} sh -c "nice -n 10 '$OUT/battle_test' '$ROOT/Tools/sea_live/serve.mjs' '$ROOT/Content/Rules/campaign-rules.js' '$ROOT/Content/Models/Ships' {}" || BAD=1
exit "$BAD"
